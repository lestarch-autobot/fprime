// ======================================================================
// \title  FileDownlinkRulesTester.cpp
// \brief  Black-box, rules-based tests for FileDownlink
//
// The component is driven only through its ports and commands, and
// observed only through its packets, events, telemetry, command responses
// and port calls. Expected behavior comes from a shadow model of the
// queue of files, of the downlink under way and of the cooldown.
// ======================================================================

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <CFDP/Checksum/Checksum.hpp>
#include <Fw/FilePacket/FilePacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Fw/Types/String.hpp>
#include <Os/File.hpp>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "FileDownlinkGTestBase.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileDownlink/FileDownlink.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "config/FileDownlinkCfg.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 100;

constexpr U32 RULES_COOLDOWN = 30;         //!< Cooldown time
constexpr U32 RULES_CYCLE = 10;            //!< Time between two calls to Run
constexpr U32 RULES_FILE_QUEUE_DEPTH = 4;  //!< Files that can wait for their downlink

// Opcodes of the commands, as the model of the component defines them
constexpr FwOpcodeType RULES_OPCODE_SEND_FILE = 0x0;
constexpr FwOpcodeType RULES_OPCODE_CANCEL = 0x1;
constexpr FwOpcodeType RULES_OPCODE_SEND_PARTIAL = 0x2;

//! Most data bytes in one packet
constexpr U32 MAX_DATA_SIZE =
    FILEDOWNLINK_INTERNAL_BUFFER_SIZE - Fw::FilePacket::DataPacket::HEADERSIZE - sizeof(FwPacketDescriptorType);

//! The files that the rules ask for
enum FileKind {
    FILE_SMALL,    //!< Fits in one packet
    FILE_EXACT,    //!< Fills one packet exactly
    FILE_LARGE,    //!< Takes several packets
    FILE_EMPTY,    //!< Has no data
    FILE_MISSING,  //!< Does not exist
    FILE_OUTSIDE,  //!< Is outside of the directory that the component may read
    NUM_FILES
};

}  // namespace

class FileDownlinkRulesTester : public FileDownlinkGTestBase {
  public:
    FileDownlinkRulesTester() : FileDownlinkGTestBase("Tester", RULES_MAX_HISTORY), component("FileDownlink") {
        this->component.configure(RULES_COOLDOWN, RULES_CYCLE, RULES_FILE_QUEUE_DEPTH);
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_Run(0, this->component.get_Run_InputPort(0));
        this->connect_to_SendFile(0, this->component.get_SendFile_InputPort(0));
        this->connect_to_bufferReturn(0, this->component.get_bufferReturn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
        this->component.set_FileComplete_OutputPort(0, this->get_from_FileComplete(0));
        this->component.set_bufferSendOut_OutputPort(0, this->get_from_bufferSendOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
        this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
        this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
        this->component.set_textEventOut_OutputPort(0, this->get_from_textEventOut(0));
        this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));

        // The component may read the working directory and what is below it
        char cwd[1024] = {};
        EXPECT_NE(nullptr, getcwd(cwd, sizeof(cwd) - 2));
        (void)strcat(cwd, "/");
        this->component.configure(cwd);

        // The files, in a directory of this process. The names fit in a command argument.
        this->m_directory = "fd_rules_" + std::to_string(getpid());
        EXPECT_EQ(0, mkdir(this->m_directory.c_str(), 0777));
        this->m_names[FILE_SMALL] = this->m_directory + "/small.bin";
        this->m_names[FILE_EXACT] = this->m_directory + "/exact.bin";
        this->m_names[FILE_LARGE] = this->m_directory + "/large.bin";
        this->m_names[FILE_EMPTY] = this->m_directory + "/empty.bin";
        this->m_names[FILE_MISSING] = this->m_directory + "/missing.bin";
        this->m_names[FILE_OUTSIDE] = "/etc/hostname";
        this->m_contents[FILE_SMALL].resize(10);
        this->m_contents[FILE_EXACT].resize(MAX_DATA_SIZE);
        this->m_contents[FILE_LARGE].resize(3 * MAX_DATA_SIZE + 17);
        for (U32 kind = 0; kind <= FILE_EMPTY; kind++) {
            for (U8& byte : this->m_contents[kind]) {
                byte = static_cast<U8>(STest::Pick::any());
            }
            this->writeFile(kind);
        }
    }

    ~FileDownlinkRulesTester() {
        for (U32 kind = 0; kind <= FILE_EMPTY; kind++) {
            (void)remove(this->m_names[kind].c_str());
        }
        (void)rmdir(this->m_directory.c_str());
        this->component.deinit();
    }

    // ----------------------------------------------------------------------
    // Rules (group: Downlink)
    // ----------------------------------------------------------------------

    //! Command the downlink of a whole file
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, SendFileCommand);

    //! Command the downlink of a part of a file
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, SendPartialCommand);

    //! Ask for a downlink through the port; the names may be too long
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, SendFilePort);

    //! Run a cycle: start the next file, or count the cooldown down
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, Run);

    //! Return the buffer of the last packet: the next packet goes out, or the file is done
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, ReturnBuffer);

    //! Return a buffer that is not the one of the last packet
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, ReturnStaleBuffer);

    //! Command the cancellation of the downlink
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, Cancel);

    //! Shorten the file whose downlink is under way, so that it cannot be read
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, TruncateFile);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FileDownlinkRulesTester, Downlink, Ping);

  public:
    //! Apply the Downlink rules in a random order
    void runRandomScenario(U32 steps) {
        Downlink__SendFileCommand sendFileCommand;
        Downlink__SendPartialCommand sendPartialCommand;
        Downlink__SendFilePort sendFilePort;
        Downlink__Run run;
        Downlink__ReturnBuffer returnBuffer;
        Downlink__ReturnStaleBuffer returnStaleBuffer;
        Downlink__Cancel cancel;
        Downlink__TruncateFile truncateFile;
        Downlink__Ping ping;
        // Buffers come back often, so that files finish; cancellations and damage are rare
        STest::Rule<FileDownlinkRulesTester>* rules[] = {&sendFileCommand,
                                                         &sendPartialCommand,
                                                         &sendPartialCommand,
                                                         &sendFilePort,
                                                         &sendFilePort,
                                                         &run,
                                                         &run,
                                                         &run,
                                                         &run,
                                                         &run,
                                                         &run,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnBuffer,
                                                         &returnStaleBuffer,
                                                         &cancel,
                                                         &truncateFile,
                                                         &ping};
        STest::RandomScenario<FileDownlinkRulesTester> random("Random Downlink rules", rules,
                                                              FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FileDownlinkRulesTester> bounded("Bounded random Downlink rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Keep the bytes of each packet, and the buffer to return
    void from_bufferSendOut_handler(FwIndexType portNum, Fw::Buffer& buffer) override {
        this->m_packets.push_back(std::vector<U8>(buffer.getData(), buffer.getData() + buffer.getSize()));
        this->m_lastBuffer = buffer;
    }

  private:
    enum class Mode { IDLE, WAIT, CANCEL, COOLDOWN };
    enum class Step { START, DATA, END, CANCEL };

    //! A request for a downlink
    struct Request {
        bool isCommand;       //!< By command, or by port
        FwOpcodeType opcode;  //!< The opcode of the command
        U32 cmdSeq;           //!< The sequence number of the command
        U32 context;          //!< The context returned to the caller of the port
        U32 file;             //!< The file asked for
        std::string dest;     //!< The destination name
        U32 offset;           //!< The first byte to send
        U32 length;           //!< The number of bytes to send: 0 for all
    };

    //! Run the component task once
    void dispatch() { ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component)); }

    //! Forget what the component sent so far
    void clear() {
        this->clearHistory();
        this->m_packets.clear();
    }

    //! Write a file with its contents
    void writeFile(U32 kind) {
        std::ofstream stream(this->m_names[kind], std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char*>(this->m_contents[kind].data()),
                     static_cast<std::streamsize>(this->m_contents[kind].size()));
        ASSERT_TRUE(stream.good());
    }

    //! Pick the file and the destination of a request
    void pickRequest(Request& request) {
        request.file = STest::Pick::lowerUpper(0, NUM_FILES - 1);
        request.dest = "dest" + std::to_string(STest::Pick::lowerUpper(0, 99)) + ".bin";
        request.cmdSeq = STest::Pick::any();
        request.context = std::numeric_limits<U32>::max();
        request.offset = 0;
        request.length = 0;
    }

    //! Pick the part of the file that a request asks for: within the file, at its end, or beyond
    void pickPart(Request& request) {
        const U32 size = static_cast<U32>(this->m_contents[request.file].size());
        switch (STest::Pick::lowerUpper(0, 4)) {
            case 0:
                request.offset = 0;
                break;
            case 1:
                request.offset = STest::Pick::lowerUpper(0, size);
                break;
            case 2:
                request.offset = size + STest::Pick::lowerUpper(0, 3);
                break;
            case 3:
                request.offset = (size > 0) ? (size - 1) : 0;
                break;
            default:
                request.offset = STest::Pick::any();
                break;
        }
        switch (STest::Pick::lowerUpper(0, 4)) {
            case 0:
                request.length = 0;
                break;
            case 1:
                request.length = STest::Pick::lowerUpper(1, size + 5);
                break;
            case 2:
                request.length = (request.offset < size) ? (size - request.offset) : 1;
                break;
            case 3:
                request.length = std::numeric_limits<U32>::max() - STest::Pick::lowerUpper(0, 3);
                break;
            default:
                request.length = STest::Pick::lowerUpper(1, MAX_DATA_SIZE + 1);
                break;
        }
    }

    //! Check that a command is queued, or refused when no more files can wait
    void checkCommandQueued(const Request& request) {
        ASSERT_EVENTS_SIZE(0);
        ASSERT_EQ(0U, this->m_packets.size());
        if (this->m_queue.size() < RULES_FILE_QUEUE_DEPTH) {
            // The response comes when the downlink ends
            ASSERT_CMD_RESPONSE_SIZE(0);
            this->m_queue.push_back(request);
        } else {
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, request.opcode, request.cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        }
    }

    //! Check the report that ends the request under way.
    //! The default configuration reports success, whatever the outcome.
    void checkDone() {
        if (this->m_current.isCommand) {
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, this->m_current.opcode, this->m_current.cmdSeq, Fw::CmdResponse::OK);
            ASSERT_from_FileComplete_SIZE(0);
        } else {
            ASSERT_CMD_RESPONSE_SIZE(0);
            ASSERT_from_FileComplete_SIZE(1);
            ASSERT_from_FileComplete(
                0, Svc::SendFileResponse(SendFileStatus(SendFileStatus::STATUS_OK), this->m_current.context));
        }
    }

    //! Check that one more warning is counted
    void checkWarning() {
        this->m_warnings++;
        ASSERT_TLM_Warnings_SIZE(1);
        ASSERT_TLM_Warnings(0, this->m_warnings);
    }

    //! Check that one packet went out, and read it
    void checkPacket(Fw::FilePacket& packet, Fw::FilePacket::Type type, U32 sequenceIndex) {
        ASSERT_EQ(1U, this->m_packets.size());
        std::vector<U8>& bytes = this->m_packets[0];
        ASSERT_GT(bytes.size(), sizeof(FwPacketDescriptorType));
        const Fw::Buffer buffer(&bytes[sizeof(FwPacketDescriptorType)],
                                static_cast<Fw::Buffer::SizeType>(bytes.size() - sizeof(FwPacketDescriptorType)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.fromBuffer(buffer));
        ASSERT_EQ(type, packet.asHeader().getType());
        ASSERT_EQ(sequenceIndex, packet.asHeader().getSequenceIndex());
        this->m_packetsSent++;
        ASSERT_TLM_PacketsSent_SIZE(1);
        ASSERT_TLM_PacketsSent(0, this->m_packetsSent);
    }

    //! The downlink under way is over: the cooldown starts
    void startCooldown() {
        this->m_mode = Mode::COOLDOWN;
        this->m_timer = 0;
        if (this->m_truncated) {
            // Put the file back for the requests to come
            this->writeFile(this->m_current.file);
            this->m_truncated = false;
        }
    }

    //! Check the start of the next file in the queue
    void checkStart() {
        this->m_current = this->m_queue.front();
        this->m_queue.pop_front();
        const char* const source = this->m_names[this->m_current.file].c_str();
        const char* const dest = this->m_current.dest.c_str();
        const U32 size = static_cast<U32>(this->m_contents[this->m_current.file].size());
        const U32 offset = this->m_current.offset;
        U32 length = this->m_current.length;

        if (this->m_current.file == FILE_MISSING) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_FileOpenError_SIZE(1);
            ASSERT_EVENTS_FileOpenError(0, source);
        } else if (this->m_current.file == FILE_OUTSIDE) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_SourceOutOfSandbox_SIZE(1);
            ASSERT_EVENTS_SourceOutOfSandbox(0, source);
        } else if (size == 0) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_DownlinkZeroSizeFile_SIZE(1);
            ASSERT_EVENTS_DownlinkZeroSizeFile(0, source);
        } else if (offset >= size) {
            // Nothing to send from there: this is not counted as a warning, and a cooldown follows
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_DownlinkPartialFail_SIZE(1);
            ASSERT_EVENTS_DownlinkPartialFail(0, source, dest, offset, size);
            ASSERT_TLM_SIZE(0);
            ASSERT_EQ(0U, this->m_packets.size());
            this->checkDone();
            this->startCooldown();
            return;
        } else {
            // The downlink starts. A part that goes beyond the end of the file is cut there.
            if (length > size - offset) {
                ASSERT_EVENTS_SIZE(2);
                ASSERT_EVENTS_DownlinkPartialWarning_SIZE(1);
                ASSERT_EVENTS_DownlinkPartialWarning(0, offset, length, size, source, dest);
                length = size - offset;
            } else {
                ASSERT_EVENTS_SIZE(1);
            }
            if (length == 0) {
                length = size - offset;
            }
            ASSERT_EVENTS_SendStarted_SIZE(1);
            ASSERT_EVENTS_SendStarted(0, length, source, dest);
            Fw::FilePacket packet;
            this->checkPacket(packet, Fw::FilePacket::T_START, 0);
            const Fw::FilePacket::StartPacket& start = packet.asStartPacket();
            ASSERT_EQ(size, start.getFileSize());
            ASSERT_EQ(std::string(source),
                      std::string(start.getSourcePath().getValue(), start.getSourcePath().getLength()));
            ASSERT_EQ(std::string(dest),
                      std::string(start.getDestinationPath().getValue(), start.getDestinationPath().getLength()));
            ASSERT_TLM_SIZE(1);
            ASSERT_CMD_RESPONSE_SIZE(0);
            ASSERT_from_FileComplete_SIZE(0);
            this->m_mode = Mode::WAIT;
            this->m_step = Step::START;
            this->m_sequenceIndex = 1;
            this->m_offset = offset;
            this->m_end = offset + length;
            this->m_checksum = CFDP::Checksum();
            return;
        }
        // The file cannot be sent: a warning is counted, and the next file can start at once
        this->checkWarning();
        ASSERT_TLM_SIZE(1);
        ASSERT_EQ(0U, this->m_packets.size());
        this->checkDone();
    }

  private:
    FileDownlink component;  //!< Component under test

    // The files
    std::string m_directory;
    std::string m_names[NUM_FILES];
    std::vector<U8> m_contents[NUM_FILES];

    // What the component sent
    std::vector<std::vector<U8>> m_packets;  //!< The packets since the last clear
    Fw::Buffer m_lastBuffer;                 //!< The buffer of the last packet

    // Model
    std::deque<Request> m_queue;  //!< The requests that wait
    Request m_current = {};       //!< The request under way
    Mode m_mode = Mode::IDLE;     //!< What the component is doing
    Step m_step = Step::START;    //!< The last packet sent for the file under way
    U32 m_sequenceIndex = 0;      //!< The sequence index of the next packet
    U32 m_offset = 0;             //!< The next byte to send
    U32 m_end = 0;                //!< The byte after the last one to send
    CFDP::Checksum m_checksum;    //!< The checksum of the bytes sent
    U32 m_timer = 0;              //!< The time spent in the cooldown
    bool m_truncated = false;     //!< Whether the file under way was shortened
    U32 m_nextContext = 0;        //!< The context of the next request by port
    U32 m_packetsSent = 0;        //!< Telemetry: packets sent
    U32 m_filesSent = 0;          //!< Telemetry: files sent
    U32 m_warnings = 0;           //!< Telemetry: warnings
};

// ----------------------------------------------------------------------
// Requests
// ----------------------------------------------------------------------

bool FileDownlinkRulesTester::Downlink__SendFileCommand__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__SendFileCommand__action() {
    this->clear();
    Request request;
    this->pickRequest(request);
    request.isCommand = true;
    request.opcode = RULES_OPCODE_SEND_FILE;
    this->sendCmd_SendFile(0, request.cmdSeq, Fw::CmdStringArg(this->m_names[request.file].c_str()),
                           Fw::CmdStringArg(request.dest.c_str()));
    this->dispatch();
    this->checkCommandQueued(request);
}

bool FileDownlinkRulesTester::Downlink__SendPartialCommand__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__SendPartialCommand__action() {
    this->clear();
    Request request;
    this->pickRequest(request);
    this->pickPart(request);
    request.isCommand = true;
    request.opcode = RULES_OPCODE_SEND_PARTIAL;
    this->sendCmd_SendPartial(0, request.cmdSeq, Fw::CmdStringArg(this->m_names[request.file].c_str()),
                              Fw::CmdStringArg(request.dest.c_str()), request.offset, request.length);
    this->dispatch();
    this->checkCommandQueued(request);
}

bool FileDownlinkRulesTester::Downlink__SendFilePort__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__SendFilePort__action() {
    this->clear();
    Request request;
    this->pickRequest(request);
    this->pickPart(request);
    request.isCommand = false;
    request.opcode = 0;
    // One time in ten a name is as long as a file name can be, or longer: no command can carry such a name
    const U32 nameChoice = STest::Pick::lowerUpper(0, 19);
    const Fw::FileNameString fileName;
    const std::string tooLong(static_cast<size_t>(fileName.getCapacity()) + STest::Pick::lowerUpper(0, 5), 'n');
    const Fw::String source((nameChoice == 0) ? tooLong.c_str() : this->m_names[request.file].c_str());
    const Fw::String dest((nameChoice == 1) ? tooLong.c_str() : request.dest.c_str());
    ASSERT_GE(source.getCapacity(), tooLong.size());

    const Svc::SendFileResponse response = this->invoke_to_SendFile(0, source, dest, request.offset, request.length);

    // Each request takes a context, accepted or not
    request.context = this->m_nextContext;
    this->m_nextContext++;
    ASSERT_EQ(0U, this->m_packets.size());
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    if (nameChoice <= 1) {
        ASSERT_EVENTS_SIZE(1);
        if (nameChoice == 0) {
            ASSERT_EVENTS_FilenameSourceOverflow_SIZE(1);
        } else {
            ASSERT_EVENTS_FilenameDestinationOverflow_SIZE(1);
        }
        ASSERT_EQ(SendFileStatus::STATUS_ERROR, response.get_status());
        ASSERT_EQ(std::numeric_limits<U32>::max(), response.get_context());
    } else if (this->m_queue.size() < RULES_FILE_QUEUE_DEPTH) {
        ASSERT_EVENTS_SIZE(0);
        ASSERT_EQ(SendFileStatus::STATUS_OK, response.get_status());
        ASSERT_EQ(request.context, response.get_context());
        this->m_queue.push_back(request);
    } else {
        // No more files can wait
        ASSERT_EVENTS_SIZE(0);
        ASSERT_EQ(SendFileStatus::STATUS_ERROR, response.get_status());
        ASSERT_EQ(std::numeric_limits<U32>::max(), response.get_context());
    }
}

// ----------------------------------------------------------------------
// Cycles
// ----------------------------------------------------------------------

bool FileDownlinkRulesTester::Downlink__Run__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__Run__action() {
    this->clear();
    this->invoke_to_Run(0, 0);
    this->dispatch();
    if ((this->m_mode == Mode::IDLE) && (!this->m_queue.empty())) {
        this->checkStart();
        return;
    }
    if (this->m_mode == Mode::COOLDOWN) {
        if (this->m_timer >= RULES_COOLDOWN) {
            this->m_timer = 0;
            this->m_mode = Mode::IDLE;
        } else {
            this->m_timer += RULES_CYCLE;
        }
    }
    // Nothing shows: no file starts in the cycle that ends the cooldown
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    ASSERT_EQ(0U, this->m_packets.size());
}

// ----------------------------------------------------------------------
// Buffers
// ----------------------------------------------------------------------

bool FileDownlinkRulesTester::Downlink__ReturnBuffer__precondition() const {
    // A packet is out
    return (this->m_mode == Mode::WAIT) || (this->m_mode == Mode::CANCEL);
}

void FileDownlinkRulesTester::Downlink__ReturnBuffer__action() {
    Fw::Buffer buffer = this->m_lastBuffer;
    this->clear();
    this->invoke_to_bufferReturn(0, buffer);
    this->dispatch();

    const char* const source = this->m_names[this->m_current.file].c_str();
    const char* const dest = this->m_current.dest.c_str();

    if ((this->m_step == Step::END) || (this->m_step == Step::CANCEL)) {
        // The last packet is back: the file is done
        ASSERT_EVENTS_SIZE(1);
        if (this->m_step == Step::END) {
            // A cancellation that comes after the last data packet changes nothing
            ASSERT_EVENTS_FileSent_SIZE(1);
            ASSERT_EVENTS_FileSent(0, source, dest);
            this->m_filesSent++;
            ASSERT_TLM_SIZE(1);
            ASSERT_TLM_FilesSent_SIZE(1);
            ASSERT_TLM_FilesSent(0, this->m_filesSent);
        } else {
            ASSERT_EVENTS_DownlinkCanceled_SIZE(1);
            ASSERT_EVENTS_DownlinkCanceled(0, source, dest);
            ASSERT_TLM_SIZE(0);
        }
        ASSERT_EQ(0U, this->m_packets.size());
        this->checkDone();
        this->startCooldown();
        return;
    }

    Fw::FilePacket packet;
    if (this->m_step == Step::DATA) {
        // All the data is out: the end packet carries the checksum of what was sent
        this->checkPacket(packet, Fw::FilePacket::T_END, this->m_sequenceIndex);
        CFDP::Checksum checksum;
        packet.asEndPacket().getChecksum(checksum);
        ASSERT_EQ(this->m_checksum.getValue(), checksum.getValue());
        this->m_step = Step::END;
    } else if (this->m_mode == Mode::CANCEL) {
        this->checkPacket(packet, Fw::FilePacket::T_CANCEL, this->m_sequenceIndex);
        this->m_step = Step::CANCEL;
    } else {
        const U32 remaining = this->m_end - this->m_offset;
        const U32 size = FW_MIN(remaining, MAX_DATA_SIZE);
        if (this->m_truncated) {
            // The data is no longer there: the downlink stops
            ASSERT_EVENTS_SIZE(2);
            ASSERT_EVENTS_FileReadError_SIZE(1);
            ASSERT_EVENTS_FileReadError(0, source, Os::File::BAD_SIZE);
            ASSERT_EVENTS_SendDataFail_SIZE(1);
            ASSERT_EVENTS_SendDataFail(0, source, this->m_offset);
            this->checkWarning();
            ASSERT_TLM_SIZE(1);
            ASSERT_EQ(0U, this->m_packets.size());
            this->checkDone();
            this->startCooldown();
            return;
        }
        this->checkPacket(packet, Fw::FilePacket::T_DATA, this->m_sequenceIndex);
        const Fw::FilePacket::DataPacket& data = packet.asDataPacket();
        ASSERT_EQ(this->m_offset, data.getByteOffset());
        ASSERT_EQ(size, data.getDataSize());
        const U8* const expected = &this->m_contents[this->m_current.file][this->m_offset];
        ASSERT_EQ(0, memcmp(expected, data.getData(), size));
        this->m_checksum.update(expected, this->m_offset, size);
        this->m_sequenceIndex++;
        this->m_offset += size;
        if (this->m_offset == this->m_end) {
            this->m_step = Step::DATA;
        }
    }
    // One packet is out again, and nothing else shows
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(1);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    this->m_mode = Mode::WAIT;
}

bool FileDownlinkRulesTester::Downlink__ReturnStaleBuffer__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__ReturnStaleBuffer__action() {
    this->clear();
    // A buffer that the component did not send last: its context is ahead of all those in use
    U8 data[4] = {};
    Fw::Buffer buffer(data, sizeof(data), this->m_lastBuffer.getContext() + STest::Pick::lowerUpper(1, 1000));
    this->invoke_to_bufferReturn(0, buffer);
    this->dispatch();
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    ASSERT_EQ(0U, this->m_packets.size());
}

// ----------------------------------------------------------------------
// Cancel, truncate, ping
// ----------------------------------------------------------------------

bool FileDownlinkRulesTester::Downlink__Cancel__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__Cancel__action() {
    this->clear();
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_Cancel(0, cmdSeq);
    this->dispatch();
    // Accepted in any state; it only acts on a downlink under way
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, RULES_OPCODE_CANCEL, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_EQ(0U, this->m_packets.size());
    if (this->m_mode == Mode::WAIT) {
        this->m_mode = Mode::CANCEL;
    }
}

bool FileDownlinkRulesTester::Downlink__TruncateFile__precondition() const {
    return ((this->m_mode == Mode::WAIT) || (this->m_mode == Mode::CANCEL)) && (!this->m_truncated);
}

void FileDownlinkRulesTester::Downlink__TruncateFile__action() {
    ASSERT_EQ(0, truncate(this->m_names[this->m_current.file].c_str(), 0));
    this->m_truncated = true;
}

bool FileDownlinkRulesTester::Downlink__Ping__precondition() const {
    return true;
}

void FileDownlinkRulesTester::Downlink__Ping__action() {
    this->clear();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

TEST(FileDownlinkRules, Random) {
    REQUIREMENT("FD-001");
    REQUIREMENT("FD-002");
    REQUIREMENT("FD-003");
    REQUIREMENT("FD-004");
    STest::Random::seed();
    FileDownlinkRulesTester tester;
    tester.runRandomScenario(20000);
}

}  // namespace Svc
