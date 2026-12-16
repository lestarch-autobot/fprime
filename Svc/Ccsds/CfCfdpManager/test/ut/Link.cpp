// ======================================================================
// \title  Link.cpp
// \brief  Scratch directory, file helpers and a PDU link between two nodes
// ======================================================================
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <Fw/Types/Assert.hpp>
#include <Svc/Ccsds/CfCfdpManager/test/ut/Link.hpp>
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {
void removeTree(const std::string& path) {
    // a link is removed, not followed
    struct stat status;
    const bool isDirectory = (::lstat(path.c_str(), &status) == 0) && S_ISDIR(status.st_mode);
    DIR* const dir = isDirectory ? ::opendir(path.c_str()) : nullptr;
    if (dir != nullptr) {
        for (struct dirent* entry = ::readdir(dir); entry != nullptr; entry = ::readdir(dir)) {
            const std::string name(entry->d_name);
            if ((name != ".") && (name != "..")) {
                removeTree(path + "/" + name);
            }
        }
        (void)::closedir(dir);
        (void)::rmdir(path.c_str());
    } else {
        (void)::unlink(path.c_str());
    }
}
}  // namespace

ScratchDir ::ScratchDir() {
    // Not under TMPDIR: the paths are command arguments, which hold FW_CMD_STRING_MAX_SIZE characters
    std::string pattern = "/tmp/cfXXXXXX";
    // No test runs without a directory of its own
    const char* const created = ::mkdtemp(&pattern[0]);
    FW_ASSERT(created != nullptr);
    m_root = pattern;
}

const std::string& defaultTmpDir() {
    static const ScratchDir scratch;
    return scratch.root();
}

ScratchDir ::~ScratchDir() {
    removeTree(m_root);
}

std::string ScratchDir ::path(const std::string& name) const {
    return m_root + "/" + name;
}

std::string ScratchDir ::mkdir(const std::string& name) const {
    const std::string full = this->path(name);
    EXPECT_EQ(::mkdir(full.c_str(), 0700), 0) << full;
    return full;
}

void writeFile(const std::string& path, FwSizeType size, U32 seed) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    ASSERT_TRUE(file.good()) << path;
    U32 state = seed;
    for (FwSizeType i = 0; i < size; i++) {
        state = (state * 1664525U) + 1013904223U;
        file.put(static_cast<char>(state >> 24));
    }
}

std::vector<U8> readFile(const std::string& path, bool& exists) {
    std::vector<U8> content;
    std::ifstream file(path, std::ios::binary);
    exists = file.good();
    if (exists) {
        content.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    return content;
}

bool fileExists(const std::string& path) {
    struct stat info;
    return ::stat(path.c_str(), &info) == 0;
}

U32 countEntries(const std::string& path) {
    U32 count = 0;
    DIR* const dir = ::opendir(path.c_str());
    if (dir != nullptr) {
        for (struct dirent* entry = ::readdir(dir); entry != nullptr; entry = ::readdir(dir)) {
            const std::string name(entry->d_name);
            if ((name != ".") && (name != "..")) {
                count++;
            }
        }
        (void)::closedir(dir);
    }
    return count;
}

U32 removeEntries(const std::string& path) {
    std::vector<std::string> names;
    DIR* const dir = ::opendir(path.c_str());
    if (dir != nullptr) {
        for (struct dirent* entry = ::readdir(dir); entry != nullptr; entry = ::readdir(dir)) {
            const std::string name(entry->d_name);
            if ((name != ".") && (name != "..")) {
                names.push_back(name);
            }
        }
        (void)::closedir(dir);
    }
    U32 removed = 0;
    for (const std::string& name : names) {
        removed += (::unlink((path + "/" + name).c_str()) == 0) ? 1 : 0;
    }
    return removed;
}

void Link ::deliver(Node& from, Node& to, LinkDirection direction, std::vector<Pdu>& record) {
    std::vector<Pdu> pdus;
    pdus.swap(from.outbox);
    for (Pdu& pdu : pdus) {
        pdu.step = m_step;
        record.push_back(pdu);
        if (!this->filter || this->filter(direction, pdu)) {
            to.receive(pdu);
        }
    }
}

void Link ::step() {
    m_a.cycle();
    m_b.cycle();
    this->deliver(m_a, m_b, LinkDirection::A_TO_B, this->fromA);
    this->deliver(m_b, m_a, LinkDirection::B_TO_A, this->fromB);
    m_step++;
}

bool Link ::run(U32 maxSteps, const std::function<bool()>& done) {
    for (U32 i = 0; i < maxSteps; i++) {
        if (done()) {
            return true;
        }
        this->step();
    }
    return done();
}

namespace PduField {

bool isFileData(const Pdu& pdu) {
    return !pdu.bytes.empty() && ((pdu.bytes[0] & 0x10) != 0);
}

FwSizeType headerSize(const Pdu& pdu) {
    if (pdu.bytes.size() < 4) {
        return 4;
    }
    return 4 + (2 * (((pdu.bytes[3] >> 4) & 0x7U) + 1U)) + ((pdu.bytes[3] & 0x7U) + 1U);
}

U8 directive(const Pdu& pdu) {
    const FwSizeType offset = headerSize(pdu);
    if (isFileData(pdu) || (pdu.bytes.size() <= offset)) {
        return 0;
    }
    return pdu.bytes[offset];
}

std::string hex(const Pdu& pdu) {
    std::string text;
    char octet[4];
    for (const U8 value : pdu.bytes) {
        (void)::snprintf(octet, sizeof(octet), "%02x ", value);
        text += octet;
    }
    return text;
}

}  // namespace PduField

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
