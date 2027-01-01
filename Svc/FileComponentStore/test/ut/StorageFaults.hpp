// ======================================================================
// \title  StorageFaults.hpp
// \brief  TEST ONLY: log of, and fault injection into, the Os calls of FileComponentStore
// ======================================================================

#ifndef Svc_FileComponentStore_StorageFaults_HPP
#define Svc_FileComponentStore_StorageFaults_HPP

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Fw/FPrimeBasicTypes.hpp"
#include "Os/test/ut/interceptors/DirectoryTestInterceptor.hpp"
#include "Os/test/ut/interceptors/FileSystemTestInterceptor.hpp"
#include "Os/test/ut/interceptors/FileTestInterceptor.hpp"

namespace Svc {

//! Installs the Os::File, Os::FileSystem and Os::Directory test interceptors for its lifetime. Every call is logged
//! and passed to the real implementation unless a fault is armed for it
class StorageFaults {
  public:
    //! The Os calls the component can make
    enum class Op { OPEN, SIZE, READ, WRITE, FLUSH, CLOSE, RENAME, REMOVE, MKDIR };

    //! What an armed fault does to a call
    enum class Effect {
        FAIL,   //!< The call does nothing and returns the fault status
        SHORT,  //!< A read or write transfers half the bytes and returns OP_OK
    };

    //! One logged call
    struct Call {
        Op op;             //!< The operation
        std::string path;  //!< Path of the file (source path of a rename)
        std::string dest;  //!< Destination path of a rename
        bool forWriting;   //!< OPEN only: whether the file was opened for writing
    };

    StorageFaults();
    ~StorageFaults();

    //! Arm a fault on calls of one operation whose path ends with suffix
    //! \param skip number of matching calls passed through before the fault
    //! \param count number of matching calls that fail
    void failOp(Op op,
                const std::string& suffix,
                I32 status,
                U32 skip = 0,
                U32 count = 1,
                Effect effect = Effect::FAIL);

    //! Arm a fault on the fallible call (every operation but CLOSE) with the given index, counted from now
    //! \param kill whether the process dies there: a write transfers half its bytes, and that call and every
    //!        later one fail, until revive()
    void failCall(U32 index, bool kill);

    //! Remove every armed fault and end a kill
    void revive();

    //! Clear the call log
    void clearLog();

    //! Number of logged calls of one operation whose path ends with suffix
    U32 count(Op op, const std::string& suffix = "") const;

    //! Number of logged fallible calls
    U32 fallibleCalls() const;

    //! The call log
    std::vector<Call> calls;

    //! Called at each logged call, before it is decided, if set
    std::function<void(Op)> onCall;

  private:
    enum class Action { PASS, FAIL, SHORT, PARTIAL_THEN_FAIL };

    struct Fault {
        Op op;
        std::string suffix;
        I32 status;
        U32 skip;
        U32 count;
        Effect effect;
    };

    //! Log a call and decide what happens to it
    Action intercept(Op op,
                     const std::string& path,
                     I32& status,
                     const std::string& dest = "",
                     bool forWriting = false);

    class FileInterceptor : public Os::Test::FileTestInterceptor {
      public:
        explicit FileInterceptor(StorageFaults& faults) : m_faults(faults) {}
        Status open(Os::FileInterface& real, const char* path, Mode mode, OverwriteType overwrite) override;
        void close(Os::FileInterface& real) override;
        Status size(Os::FileInterface& real, FwSizeType& size_result) override;
        Status flush(Os::FileInterface& real) override;
        Status read(Os::FileInterface& real, U8* buffer, FwSizeType& size, WaitType wait) override;
        Status write(Os::FileInterface& real, const U8* buffer, FwSizeType& size, WaitType wait) override;

      private:
        StorageFaults& m_faults;
        std::map<Os::FileInterface*, std::string> m_paths;  //!< Path of each open file
    };

    class FileSystemInterceptor : public Os::Test::FileSystemTestInterceptor {
      public:
        explicit FileSystemInterceptor(StorageFaults& faults) : m_faults(faults) {}
        Status _removeFile(Os::FileSystemInterface& real, const char* path) override;
        Status _rename(Os::FileSystemInterface& real, const char* sourcePath, const char* destPath) override;

      private:
        StorageFaults& m_faults;
    };

    class DirectoryInterceptor : public Os::Test::DirectoryTestInterceptor {
      public:
        explicit DirectoryInterceptor(StorageFaults& faults) : m_faults(faults) {}
        Status open(Os::DirectoryInterface& real, const char* path, OpenMode mode) override;

      private:
        StorageFaults& m_faults;
    };

    std::vector<Fault> m_faults;
    bool m_indexArmed = false;
    U32 m_index = 0;
    U32 m_seen = 0;
    bool m_kill = false;
    bool m_dead = false;
    FileInterceptor m_file;
    FileSystemInterceptor m_fileSystem;
    DirectoryInterceptor m_directory;
};

}  // namespace Svc

#endif
