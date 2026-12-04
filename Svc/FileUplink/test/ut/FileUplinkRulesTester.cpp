// ======================================================================
// \title  FileUplinkRulesTester.cpp
// \brief  Black-box, rules-based tests for FileUplink
//
// The component is driven only through its input ports and observed only
// through its output ports, events, telemetry and the files it writes.
// Expected behavior comes from a shadow model of the uplink protocol.
// ======================================================================

#include <gtest/gtest.h>
#include <sys/stat.h>
#include <unistd.h>
#include <CFDP/Checksum/Checksum.hpp>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/FilePacket/FilePacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "FileUplinkGTestBase.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileUplink/FileUplink.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;
constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr FwSizeType RULES_MAX_HISTORY = 10;

constexpr U32 DESCRIPTOR_SIZE = static_cast<U32>(sizeof(FwPacketDescriptorType));
constexpr U32 MAX_FILE_SIZE = 300;
constexpr U32 MAX_DATA_SIZE = 64;
constexpr U32 NUM_FILES = 3;

// Values the component reports for its receive mode
constexpr U32 MODE_START = 0;
constexpr U32 MODE_DATA = 1;

// Limits of the throttled events
constexpr U32 THROTTLE_INVALID_MODE = 5;
constexpr U32 THROTTLE_OUT_OF_BOUNDS = 5;
constexpr U32 THROTTLE_OUT_OF_ORDER = 20;
constexpr U32 THROTTLE_DUPLICATE = 20;

}  // namespace

class FileUplinkRulesTester : public FileUplinkGTestBase {
  public:
    FileUplinkRulesTester() : FileUplinkGTestBase("Tester", RULES_MAX_HISTORY), component("FileUplink") {
        this->init();
        this->component.init(RULES_QUEUE_DEPTH, RULES_INSTANCE);
        this->connect_to_bufferSendIn(0, this->component.get_bufferSendIn_InputPort(0));
        this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
        this->component.set_bufferSendOut_OutputPort(0, this->get_from_bufferSendOut(0));
        this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
        this->component.set_fileAnnounce_OutputPort(0, this->get_from_fileAnnounce(0));
        this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
        this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));
        this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));
        this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));
        // Uplinked files go to a directory of their own
        char directory[32];
        (void)snprintf(directory, sizeof(directory), "fu_rules_%d", static_cast<int>(getpid()));
        this->m_directory = directory;
        (void)::mkdir(directory, 0777);
        // Only files in that directory may be written
        this->component.configure(directory);
    }

    ~FileUplinkRulesTester() {
        for (const auto& file : this->m_contents) {
            (void)::unlink(file.first.c_str());
        }
        (void)::rmdir(this->m_directory.c_str());
        this->component.deinit();
    }

    // ----------------------------------------------------------------------
    // Rules (group: Uplink)
    // ----------------------------------------------------------------------

    //! Send a START packet: a file is opened, unless its path is unusable
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, Start);

    //! Send a DATA packet: in order, duplicated, out of order or out of bounds
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, Data);

    //! Send an END packet with a right or a wrong checksum
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, End);

    //! Send a CANCEL packet
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, Cancel);

    //! Send a buffer too short to hold a packet type
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, ShortBuffer);

    //! Send a packet that is not a file packet
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, WrongType);

    //! Send a file packet that cannot be decoded
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, Undecodable);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FileUplinkRulesTester, Uplink, Ping);

  public:
    //! Apply the Uplink rules in a random order
    void runRandomScenario(U32 steps) {
        Uplink__Start start;
        Uplink__Data data;
        Uplink__End end;
        Uplink__Cancel cancel;
        Uplink__ShortBuffer shortBuffer;
        Uplink__WrongType wrongType;
        Uplink__Undecodable undecodable;
        Uplink__Ping ping;
        STest::Rule<FileUplinkRulesTester>* rules[] = {&start, &data, &data,        &data,      &data,        &data,
                                                       &data,  &data, &data,        &end,       &end,         &cancel,
                                                       &data,  &data, &shortBuffer, &wrongType, &undecodable, &ping};
        STest::RandomScenario<FileUplinkRulesTester> random("Random Uplink rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FileUplinkRulesTester> bounded("Bounded random Uplink rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
        // Leave no file open
        cancel.apply(*this);
    }

  private:
    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Start a frame holding a packet type, and return the space for the rest
    Fw::Buffer startFrame(FwPacketDescriptorType descriptor) {
        Fw::Buffer whole(this->m_frame, sizeof(this->m_frame));
        const Fw::SerializeStatus status = whole.getSerializer().serializeFrom(descriptor);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, status);
        return Fw::Buffer(&this->m_frame[DESCRIPTOR_SIZE],
                          static_cast<Fw::Buffer::SizeType>(sizeof(this->m_frame)) - DESCRIPTOR_SIZE);
    }

    //! Send the first bytes of the frame and run the component task once
    void sendFrame(U32 size) {
        this->clearHistory();
        this->m_events = 0;
        this->m_warningsBefore = this->m_warnings;
        Fw::Buffer buffer(this->m_frame, size);
        this->invoke_to_bufferSendIn(0, buffer);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
        // The buffer always comes back
        ASSERT_from_bufferSendOut_SIZE(1);
        ASSERT_from_bufferSendOut(0, buffer);
        ASSERT_from_pingOut_SIZE(0);
    }

    //! Send a file packet in a frame
    template <typename Packet>
    void sendPacket(const Packet& packet) {
        Fw::Buffer space = this->startFrame(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
        space.setSize(packet.bufferSize());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.toBuffer(space));
        this->sendFrame(DESCRIPTOR_SIZE + packet.bufferSize());
        // Every file packet is counted
        this->m_packets++;
        ASSERT_TLM_PacketsReceived_SIZE(1);
        ASSERT_TLM_PacketsReceived(0, this->m_packets);
    }

    //! Model a warning. Return whether its event is emitted.
    bool warn(U32* throttleCount = nullptr, U32 throttle = 0) {
        // Warnings are counted even when their event is throttled
        this->m_warnings++;
        if (throttleCount != nullptr) {
            if (*throttleCount >= throttle) {
                return false;
            }
            (*throttleCount)++;
        }
        this->m_events++;
        return true;
    }

    //! Model the receipt of a sequence index in DATA mode
    void checkSequenceIndex(U32 sequenceIndex) {
        if (sequenceIndex != this->m_lastSequenceIndex + 1) {
            if (this->warn(&this->m_outOfOrderCount, THROTTLE_OUT_OF_ORDER)) {
                ASSERT_EVENTS_PacketOutOfOrder_SIZE(1);
                ASSERT_EVENTS_PacketOutOfOrder(0, sequenceIndex, this->m_lastSequenceIndex);
            }
        }
        this->m_lastSequenceIndex = sequenceIndex;
    }

    //! Model the receipt of a packet that START mode does not accept
    void invalidInStartMode(Fw::FilePacket::Type type) {
        if (this->warn(&this->m_invalidModeCount, THROTTLE_INVALID_MODE)) {
            ASSERT_EVENTS_InvalidReceiveMode_SIZE(1);
            ASSERT_EVENTS_InvalidReceiveMode(0, static_cast<FwPacketDescriptorType>(type), MODE_START);
        }
    }

    //! Model the return to START mode
    void goToStartMode() {
        this->m_dataMode = false;
        this->m_lastSequenceIndex = 0;
        this->m_lastWriteOk = false;
    }

    //! Check the totals that every rule leaves behind
    void checkTotals() {
        ASSERT_EVENTS_SIZE(this->m_events);
        const U32 newWarnings = this->m_warnings - this->m_warningsBefore;
        ASSERT_TLM_Warnings_SIZE(newWarnings);
        if (newWarnings > 0) {
            ASSERT_TLM_Warnings(newWarnings - 1, this->m_warnings);
        }
    }

    //! Pick the sequence index of the next packet: usually the expected one
    U32 pickSequenceIndex() const {
        const U32 choice = STest::Pick::lowerUpper(0, 9);
        if (choice == 0) {
            return STest::Pick::any();
        }
        if (choice == 1) {
            return this->m_lastSequenceIndex;
        }
        return this->m_lastSequenceIndex + 1;
    }

  private:
    FileUplink component;  //!< Component under test
    U8 m_frame[512];       //!< The frame being sent
    std::string m_directory;

    // Model
    bool m_dataMode = false;                            //!< Whether a file is being received
    U32 m_lastSequenceIndex = 0;                        //!< Sequence index of the last packet
    bool m_lastWriteOk = false;                         //!< Whether the last data packet was written
    std::string m_name;                                 //!< Path of the file being received
    U32 m_fileSize = 0;                                 //!< Announced size of the file being received
    CFDP::Checksum m_checksum;                          //!< Checksum of the data written so far
    std::map<std::string, std::vector<U8>> m_contents;  //!< Contents of each file written
    U32 m_packets = 0;                                  //!< File packets received
    U32 m_warnings = 0;                                 //!< Warnings raised
    U32 m_filesReceived = 0;                            //!< Files received
    U32 m_filesFailed = 0;                              //!< Files that failed their checksum
    U32 m_invalidModeCount = 0;                         //!< Throttle count of InvalidReceiveMode
    U32 m_outOfBoundsCount = 0;                         //!< Throttle count of PacketOutOfBounds
    U32 m_outOfOrderCount = 0;                          //!< Throttle count of PacketOutOfOrder
    U32 m_duplicateCount = 0;                           //!< Throttle count of PacketDuplicate
    U32 m_events = 0;                                   //!< Events expected from the current rule
    U32 m_warningsBefore = 0;                           //!< Warnings before the current rule
};

// ----------------------------------------------------------------------
// Start
// ----------------------------------------------------------------------

bool FileUplinkRulesTester::Uplink__Start__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__Start__action() {
    // Some files are in a directory that does not exist, or outside the directory that may be written
    const char* const prefixes[] = {"", "", "", "missing/", "../"};
    const char* const prefix = prefixes[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(prefixes) - 1)];
    const bool usable = (prefix[0] == '\0');
    char path[Fw::FilePacket::PathName::MAX_LENGTH + 1];
    (void)snprintf(path, sizeof(path), "%s/%sf%" PRIu32 ".bin", this->m_directory.c_str(), prefix,
                   STest::Pick::lowerUpper(0, NUM_FILES - 1));
    const U32 fileSize = STest::Pick::lowerUpper(0, MAX_FILE_SIZE);
    const bool wasDataMode = this->m_dataMode;

    Fw::FilePacket::StartPacket packet;
    packet.initialize(fileSize, "source.bin", path);
    this->sendPacket(packet);

    // A new file starts the throttled warnings again, except the duplicate one
    this->m_invalidModeCount = 0;
    this->m_outOfBoundsCount = 0;
    this->m_outOfOrderCount = 0;
    if (wasDataMode) {
        // The file in progress is abandoned
        if (this->warn(&this->m_invalidModeCount, THROTTLE_INVALID_MODE)) {
            ASSERT_EVENTS_InvalidReceiveMode_SIZE(1);
            ASSERT_EVENTS_InvalidReceiveMode(0, static_cast<FwPacketDescriptorType>(Fw::FilePacket::T_START),
                                             MODE_DATA);
        }
    }
    this->goToStartMode();
    this->m_name = path;
    this->m_fileSize = fileSize;
    this->m_checksum = CFDP::Checksum();
    if (usable) {
        this->m_dataMode = true;
        // The file now exists; what it already held is kept
        (void)this->m_contents[this->m_name];
    } else {
        (void)this->warn();
        ASSERT_EVENTS_FileOpenError_SIZE(1);
        ASSERT_EVENTS_FileOpenError(0, path);
    }
    this->checkTotals();
}

// ----------------------------------------------------------------------
// Data
// ----------------------------------------------------------------------

bool FileUplinkRulesTester::Uplink__Data__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__Data__action() {
    const U32 sequenceIndex = this->pickSequenceIndex();
    U8 data[MAX_DATA_SIZE];
    for (U32 index = 0; index < MAX_DATA_SIZE; index++) {
        data[index] = static_cast<U8>(STest::Pick::any());
    }
    // Pick where the data goes: usually inside the file
    const U32 fileSize = this->m_fileSize;
    U32 dataSize = 0;
    U32 byteOffset = 0;
    const U32 choice = (fileSize == 0) ? 0 : STest::Pick::lowerUpper(0, 9);
    if (choice >= 2) {
        dataSize = STest::Pick::lowerUpper(1, FW_MIN(MAX_DATA_SIZE, fileSize));
        byteOffset = STest::Pick::lowerUpper(0, fileSize - dataSize);
    } else if (choice == 1) {
        // The end of the data is beyond what a U32 can hold
        dataSize = STest::Pick::lowerUpper(1, MAX_DATA_SIZE);
        byteOffset = std::numeric_limits<U32>::max() - STest::Pick::lowerUpper(0, dataSize - 1);
    } else {
        // The data runs past the end of the file
        byteOffset =
            STest::Pick::lowerUpper((fileSize > MAX_DATA_SIZE / 2) ? (fileSize - MAX_DATA_SIZE / 2) : 0, fileSize);
        dataSize = fileSize - byteOffset + STest::Pick::lowerUpper(1, MAX_DATA_SIZE / 2);
    }
    const bool inBounds = (choice >= 2);

    Fw::FilePacket::DataPacket packet;
    packet.initialize(sequenceIndex, byteOffset, static_cast<U16>(dataSize), data);
    this->sendPacket(packet);

    if (!this->m_dataMode) {
        this->invalidInStartMode(Fw::FilePacket::T_DATA);
    } else if (this->m_lastWriteOk && (sequenceIndex == this->m_lastSequenceIndex)) {
        // A packet that was already written is skipped
        if (this->warn(&this->m_duplicateCount, THROTTLE_DUPLICATE)) {
            ASSERT_EVENTS_PacketDuplicate_SIZE(1);
            ASSERT_EVENTS_PacketDuplicate(0, sequenceIndex);
        }
    } else {
        this->checkSequenceIndex(sequenceIndex);
        if (inBounds) {
            std::vector<U8>& contents = this->m_contents[this->m_name];
            if (contents.size() < byteOffset + dataSize) {
                contents.resize(byteOffset + dataSize, 0);
            }
            (void)memcpy(&contents[byteOffset], data, dataSize);
            this->m_checksum.update(data, byteOffset, dataSize);
            this->m_lastWriteOk = true;
        } else if (this->warn(&this->m_outOfBoundsCount, THROTTLE_OUT_OF_BOUNDS)) {
            ASSERT_EVENTS_PacketOutOfBounds_SIZE(1);
            ASSERT_EVENTS_PacketOutOfBounds(0, sequenceIndex, this->m_name.c_str());
        }
    }
    this->checkTotals();
}

// ----------------------------------------------------------------------
// End
// ----------------------------------------------------------------------

bool FileUplinkRulesTester::Uplink__End__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__End__action() {
    const U32 sequenceIndex = this->pickSequenceIndex();
    // One time in four the checksum is wrong
    const bool match = (STest::Pick::lowerUpper(0, 3) != 0);
    const U32 computed = this->m_checksum.getValue();
    const U32 sent = match ? computed : (computed + STest::Pick::lowerUpper(1, 1000));

    Fw::FilePacket::EndPacket packet;
    packet.initialize(sequenceIndex, CFDP::Checksum(sent));
    this->sendPacket(packet);

    if (!this->m_dataMode) {
        this->invalidInStartMode(Fw::FilePacket::T_END);
        ASSERT_from_fileAnnounce_SIZE(0);
    } else {
        this->checkSequenceIndex(sequenceIndex);
        if (match) {
            this->m_filesReceived++;
            this->m_events++;
            ASSERT_EVENTS_FileReceived_SIZE(1);
            ASSERT_EVENTS_FileReceived(0, this->m_name.c_str());
            ASSERT_TLM_FilesReceived_SIZE(1);
            ASSERT_TLM_FilesReceived(0, this->m_filesReceived);
            ASSERT_TLM_FilesReceivedFailed_SIZE(0);
            ASSERT_from_fileAnnounce_SIZE(1);
            // The file holds what was sent
            std::ifstream stream(this->m_name, std::ios::binary);
            const std::vector<U8> actual((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            ASSERT_EQ(this->m_contents[this->m_name], actual);
        } else {
            this->m_filesFailed++;
            (void)this->warn();
            ASSERT_EVENTS_BadChecksum_SIZE(1);
            ASSERT_EVENTS_BadChecksum(0, this->m_name.c_str(), computed, sent);
            ASSERT_TLM_FilesReceivedFailed_SIZE(1);
            ASSERT_TLM_FilesReceivedFailed(0, this->m_filesFailed);
            ASSERT_TLM_FilesReceived_SIZE(0);
            ASSERT_from_fileAnnounce_SIZE(0);
        }
    }
    this->goToStartMode();
    this->checkTotals();
}

// ----------------------------------------------------------------------
// Cancel
// ----------------------------------------------------------------------

bool FileUplinkRulesTester::Uplink__Cancel__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__Cancel__action() {
    Fw::FilePacket::CancelPacket packet;
    packet.initialize(this->pickSequenceIndex());
    this->sendPacket(packet);
    this->m_events++;
    ASSERT_EVENTS_UplinkCanceled_SIZE(1);
    this->goToStartMode();
    this->checkTotals();
}

// ----------------------------------------------------------------------
// Frames that are not file packets
// ----------------------------------------------------------------------

bool FileUplinkRulesTester::Uplink__ShortBuffer__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__ShortBuffer__action() {
    this->sendFrame(STest::Pick::lowerUpper(0, DESCRIPTOR_SIZE - 1));
    this->m_events++;
    ASSERT_EVENTS_InvalidPacketReceived_SIZE(1);
    ASSERT_EVENTS_InvalidPacketReceived(0, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_UNKNOWN));
    ASSERT_TLM_SIZE(0);
    this->checkTotals();
}

bool FileUplinkRulesTester::Uplink__WrongType__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__WrongType__action() {
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(STest::Pick::any());
    if (descriptor == static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE)) {
        descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND);
    }
    (void)this->startFrame(descriptor);
    this->sendFrame(DESCRIPTOR_SIZE + STest::Pick::lowerUpper(0, 100));
    this->m_events++;
    ASSERT_EVENTS_InvalidPacketReceived_SIZE(1);
    ASSERT_EVENTS_InvalidPacketReceived(0, descriptor);
    ASSERT_TLM_SIZE(0);
    this->checkTotals();
}

bool FileUplinkRulesTester::Uplink__Undecodable__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__Undecodable__action() {
    Fw::Buffer space = this->startFrame(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
    Fw::FilePacket::StartPacket packet;
    packet.initialize(STest::Pick::any(), "source.bin", "destination.bin");
    space.setSize(packet.bufferSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.toBuffer(space));
    U32 size = packet.bufferSize();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        // Cut the packet short, leaving at least one byte
        size = STest::Pick::lowerUpper(1, size - 1);
    } else {
        // Use a packet type that does not exist
        space.getData()[0] = static_cast<U8>(STest::Pick::lowerUpper(Fw::FilePacket::T_CANCEL + 1, 0xFF));
    }
    // The packet decoder itself says how the decoding fails
    space.setSize(size);
    Fw::FilePacket decoded;
    const Fw::SerializeStatus status = decoded.fromBuffer(space);
    ASSERT_NE(Fw::FW_SERIALIZE_OK, status);

    this->sendFrame(DESCRIPTOR_SIZE + size);
    this->m_events++;
    ASSERT_EVENTS_DecodeError_SIZE(1);
    ASSERT_EVENTS_DecodeError(0, static_cast<I32>(status));
    ASSERT_TLM_SIZE(0);
    this->checkTotals();
}

// ----------------------------------------------------------------------
// Ping
// ----------------------------------------------------------------------

bool FileUplinkRulesTester::Uplink__Ping__precondition() const {
    return true;
}

void FileUplinkRulesTester::Uplink__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

TEST(FileUplinkRules, Random) {
    REQUIREMENT("FPRIME-FU-001");
    REQUIREMENT("FPRIME-FU-002");
    STest::Random::seed();
    FileUplinkRulesTester tester;
    tester.runRandomScenario(20000);
}

}  // namespace Svc
