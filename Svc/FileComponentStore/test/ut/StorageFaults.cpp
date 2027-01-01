// ======================================================================
// \title  StorageFaults.cpp
// \brief  TEST ONLY: log of, and fault injection into, the Os calls of FileComponentStore
// ======================================================================

#include "Svc/FileComponentStore/test/ut/StorageFaults.hpp"

#include "Os/Directory.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"

namespace Svc {

namespace {
bool endsWith(const std::string& text, const std::string& suffix) {
    return (text.size() >= suffix.size()) && (text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0);
}
}  // namespace

StorageFaults::StorageFaults() : m_file(*this), m_fileSystem(*this), m_directory(*this) {}

StorageFaults::~StorageFaults() {}

void StorageFaults::failOp(Op op, const std::string& suffix, I32 status, U32 skip, U32 count, Effect effect) {
    this->m_faults.push_back({op, suffix, status, skip, count, effect});
}

void StorageFaults::failCall(U32 index, bool kill) {
    this->m_indexArmed = true;
    this->m_index = index;
    this->m_seen = 0;
    this->m_kill = kill;
}

void StorageFaults::revive() {
    this->m_faults.clear();
    this->m_indexArmed = false;
    this->m_dead = false;
}

void StorageFaults::clearLog() {
    this->calls.clear();
}

U32 StorageFaults::count(Op op, const std::string& suffix) const {
    U32 result = 0;
    for (const Call& call : this->calls) {
        if ((call.op == op) && endsWith(call.path, suffix)) {
            result++;
        }
    }
    return result;
}

U32 StorageFaults::fallibleCalls() const {
    return static_cast<U32>(this->calls.size()) - this->count(Op::CLOSE);
}

StorageFaults::Action StorageFaults::intercept(Op op,
                                               const std::string& path,
                                               I32& status,
                                               const std::string& dest,
                                               bool forWriting) {
    this->calls.push_back({op, path, dest, forWriting});
    if (this->onCall) {
        this->onCall(op);
    }
    if (op == Op::CLOSE) {
        return Action::PASS;
    }
    // Status reported by a fault that names none
    const bool isFileOp = (op != Op::RENAME) && (op != Op::REMOVE) && (op != Op::MKDIR);
    status = isFileOp ? static_cast<I32>(Os::File::OTHER_ERROR)
                      : ((op == Op::MKDIR) ? static_cast<I32>(Os::Directory::OTHER_ERROR)
                                           : static_cast<I32>(Os::FileSystem::OTHER_ERROR));
    if (this->m_dead) {
        return Action::FAIL;
    }
    if (this->m_indexArmed) {
        const U32 seen = this->m_seen++;
        if (seen == this->m_index) {
            this->m_indexArmed = false;
            this->m_dead = this->m_kill;
            return (this->m_kill && (op == Op::WRITE)) ? Action::PARTIAL_THEN_FAIL : Action::FAIL;
        }
    }
    for (Fault& fault : this->m_faults) {
        if ((fault.op == op) && endsWith(path, fault.suffix) && (fault.count > 0)) {
            if (fault.skip > 0) {
                fault.skip--;
            } else {
                fault.count--;
                status = fault.status;
                return (fault.effect == Effect::SHORT) ? Action::SHORT : Action::FAIL;
            }
        }
    }
    return Action::PASS;
}

// ----------------------------------------------------------------------
// Os::File
// ----------------------------------------------------------------------

Os::File::Status StorageFaults::FileInterceptor::open(Os::FileInterface& real,
                                                      const char* path,
                                                      Mode mode,
                                                      OverwriteType overwrite) {
    I32 status = 0;
    if (this->m_faults.intercept(Op::OPEN, path, status, "", mode != Os::File::OPEN_READ) != Action::PASS) {
        return static_cast<Status>(status);
    }
    const Status realStatus = real.open(path, mode, overwrite);
    if (realStatus == Os::File::OP_OK) {
        this->m_paths[&real] = path;
    }
    return realStatus;
}

void StorageFaults::FileInterceptor::close(Os::FileInterface& real) {
    I32 status = 0;
    static_cast<void>(this->m_faults.intercept(Op::CLOSE, this->m_paths[&real], status));
    this->m_paths.erase(&real);
    // A dead process still releases its descriptors
    real.close();
}

Os::File::Status StorageFaults::FileInterceptor::size(Os::FileInterface& real, FwSizeType& size_result) {
    I32 status = 0;
    if (this->m_faults.intercept(Op::SIZE, this->m_paths[&real], status) != Action::PASS) {
        return static_cast<Status>(status);
    }
    return real.size(size_result);
}

Os::File::Status StorageFaults::FileInterceptor::flush(Os::FileInterface& real) {
    I32 status = 0;
    if (this->m_faults.intercept(Op::FLUSH, this->m_paths[&real], status) != Action::PASS) {
        return static_cast<Status>(status);
    }
    return real.flush();
}

Os::File::Status StorageFaults::FileInterceptor::read(Os::FileInterface& real,
                                                      U8* buffer,
                                                      FwSizeType& size,
                                                      WaitType wait) {
    I32 status = 0;
    const Action action = this->m_faults.intercept(Op::READ, this->m_paths[&real], status);
    if (action == Action::SHORT) {
        size = size / 2;
    } else if (action != Action::PASS) {
        return static_cast<Status>(status);
    }
    return real.read(buffer, size, wait);
}

Os::File::Status StorageFaults::FileInterceptor::write(Os::FileInterface& real,
                                                       const U8* buffer,
                                                       FwSizeType& size,
                                                       WaitType wait) {
    I32 status = 0;
    const Action action = this->m_faults.intercept(Op::WRITE, this->m_paths[&real], status);
    if (action == Action::FAIL) {
        return static_cast<Status>(status);
    }
    if (action != Action::PASS) {
        size = size / 2;
    }
    const Status realStatus = real.write(buffer, size, wait);
    return (action == Action::PARTIAL_THEN_FAIL) ? static_cast<Status>(status) : realStatus;
}

// ----------------------------------------------------------------------
// Os::FileSystem and Os::Directory
// ----------------------------------------------------------------------

Os::FileSystem::Status StorageFaults::FileSystemInterceptor::_removeFile(Os::FileSystemInterface& real,
                                                                         const char* path) {
    I32 status = 0;
    if (this->m_faults.intercept(Op::REMOVE, path, status) != Action::PASS) {
        return static_cast<Status>(status);
    }
    return real._removeFile(path);
}

Os::FileSystem::Status StorageFaults::FileSystemInterceptor::_rename(Os::FileSystemInterface& real,
                                                                     const char* sourcePath,
                                                                     const char* destPath) {
    I32 status = 0;
    if (this->m_faults.intercept(Op::RENAME, sourcePath, status, destPath) != Action::PASS) {
        return static_cast<Status>(status);
    }
    return real._rename(sourcePath, destPath);
}

Os::Directory::Status StorageFaults::DirectoryInterceptor::open(Os::DirectoryInterface& real,
                                                                const char* path,
                                                                OpenMode mode) {
    I32 status = 0;
    if (this->m_faults.intercept(Op::MKDIR, path, status) != Action::PASS) {
        return static_cast<Status>(status);
    }
    return real.open(path, mode);
}

}  // namespace Svc
