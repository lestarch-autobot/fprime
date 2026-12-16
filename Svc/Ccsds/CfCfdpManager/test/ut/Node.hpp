// ======================================================================
// \title  Node.hpp
// \brief  One CFDP entity under test: a component and the tester ports around it
//
// CfdpManager and CfCfdpManager have the same ports and commands, so one template
// drives either. A test connects two nodes with a Link.
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_TEST_NODE_HPP
#define SVC_CCSDS_CFCFDPMANAGER_TEST_NODE_HPP

#include <gtest/gtest.h>
#include <Fw/Buffer/Buffer.hpp>
#include <Fw/Cmd/CmdResponseEnumAc.hpp>
#include <Fw/Cmd/CmdString.hpp>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Prm/ParamValidEnumAc.hpp>
#include <Fw/Types/MallocAllocator.hpp>
#include <Svc/Ccsds/CfdpManager/Types/ChannelArrayParamsArrayAc.hpp>
#include <Svc/Ccsds/CfdpManager/Types/Types.hpp>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

//! One PDU on a channel, without the packet descriptor
struct Pdu {
    U8 channel;
    U32 step = 0;  //!< link step on which it was emitted, set by the Link
    std::vector<U8> bytes;
};

//! A directory private to this process for the temporary files of nodes that name none
const std::string& defaultTmpDir();

// The tests use channel 1 as a second channel
static_assert(NumChannels >= 2, "the unit tests need two or more channels");

//! Parameters a node is constructed with
struct NodeConfig {
    FwSizeType queueDepth = 10;  //!< depth of the component queue (CfCfdpManager instances only)
    EntityId localEid = 42;
    U32 chunkSize = 981;
    U8 ackLimit = 10;
    U8 nackLimit = 10;
    U32 ackTimer = 2;
    U32 inactivityTimer = 120;
    U32 maxPdusPerCycle = 64;
    //! A private directory of this process, so that no test writes in the shared /tmp
    std::string tmpDir = defaultTmpDir();
    std::string failDir = "";
    std::string moveDir = "";
    std::string rxDir = "";
    Keep rxKeepIncomplete = Keep::DELETE;
    //! Applied to channel 1 only, to test per-channel values
    std::string tmpDirChannel1 = "";
    std::string failDirChannel1 = "";
    Fw::Enabled dequeueEnabled = Fw::Enabled::ENABLED;
    U8 postInactivitySendRetries = 3;
    FwSizeType fileQueueDepth = 4;
    //! Channels bound to a remote entity, by channel (CfCfdpManager instances only)
    std::map<U8, EntityId> boundPeers;
    //! When false, ChannelConfig is not set: the component takes the default of its model
    bool setChannelConfig = true;
    //! False leaves the fileAnnounce port of a CfCfdpManager unconnected, as a topology wired for CfdpManager does
    bool connectFileAnnounce = true;
    //! False leaves ChannelPeers at the default of the model
    bool setChannelPeers = true;
    //! Rate of the run port given to configure(), in cycles per second (CfCfdpManager instances only)
    U32 ticksPerSecond = 1;
    //! Applied to each channel last, to give channels different values
    std::function<void(U8, ChannelParams&)> adjust;
    //! When false, configure() is not called: the engine is not initialized
    bool configure = true;
    //! Configure before the parameters are loaded, as a topology does
    bool configureFirst = false;

    ChannelArrayParams channels() const {
        ChannelArrayParams array;
        for (U8 i = 0; i < NumChannels; i++) {
            ChannelParams channel;
            channel.set_ack_limit(ackLimit);
            channel.set_nack_limit(nackLimit);
            channel.set_ack_timer(ackTimer);
            channel.set_inactivity_timer(inactivityTimer);
            channel.set_dequeue_enabled(dequeueEnabled);
            channel.set_move_dir(Fw::String(moveDir.c_str()));
            channel.set_max_outgoing_pdus_per_cycle(maxPdusPerCycle);
            channel.set_tmp_dir(
                Fw::String(((i == 1) && !tmpDirChannel1.empty()) ? tmpDirChannel1.c_str() : tmpDir.c_str()));
            channel.set_fail_dir(
                Fw::String(((i == 1) && !failDirChannel1.empty()) ? failDirChannel1.c_str() : failDir.c_str()));
            channel.set_rx_dir(Fw::String(rxDir.c_str()));
            channel.set_rx_keep_incomplete(rxKeepIncomplete);
            if (adjust) {
                adjust(i, channel);
            }
            array[i] = channel;
        }
        return array;
    }
};

//! What a Link needs of a CFDP entity
class Node {
  public:
    virtual ~Node() = default;
    //! Run one cycle of the schedule port and everything it queues
    virtual void cycle() = 0;
    //! Deliver one PDU to dataIn, with fill octets after it
    virtual void receive(const Pdu& pdu, FwSizeType fill = 0) = 0;
    //! Command a file send; returns true when the command succeeded
    virtual bool sendFile(U8 channel,
                          EntityId destEid,
                          Class cfdpClass,
                          Keep keep,
                          const char* src,
                          const char* dst) = 0;
    //! Command a cancel; returns true when the command succeeded
    virtual bool cancel(U8 channel, TransactionSeq seqNum, EntityId srcEid) = 0;
    //! Entity ID
    virtual EntityId eid() const = 0;

    //! PDUs emitted and not yet taken by the link
    std::vector<Pdu> outbox;
    //! When set, bufferAllocate returns no buffer
    bool failAllocation = false;
    //! When set, bufferAllocate returns a buffer one octet smaller than asked for
    bool shortAllocation = false;
    //! Buffers allocated and not yet deallocated
    U32 buffersOutstanding = 0;
};

//! Tester ports common to CfdpManagerTester and CfCfdpManagerTester.
//! Derived provides `component` and dispatchAll().
template <class Derived, class GTestBase>
class NodeMixin : public GTestBase, public Node {
  public:
    static constexpr FwSizeType MAX_HISTORY_SIZE = 1000;

    NodeMixin(const char* name, const NodeConfig& config) : GTestBase(name, MAX_HISTORY_SIZE), m_config(config) {}

    ~NodeMixin() override { EXPECT_EQ(this->buffersOutstanding, 0U) << "every allocated buffer is returned"; }

    //! Set the parameters the component loads
    void setParameters() {
        this->paramSet_LocalEid(m_config.localEid, Fw::ParamValid::VALID);
        this->paramSet_OutgoingFileChunkSize(m_config.chunkSize, Fw::ParamValid::VALID);
        this->paramSet_PostInactivitySendRetries(m_config.postInactivitySendRetries, Fw::ParamValid::VALID);
        if (m_config.setChannelConfig) {
            this->paramSet_ChannelConfig(m_config.channels(), Fw::ParamValid::VALID);
        }
    }

    EntityId eid() const override { return m_config.localEid; }

    void cycle() override {
        this->derived().invokeRun();
        this->derived().dispatchAll();
        this->returnSent();
    }

    void receive(const Pdu& pdu, FwSizeType fill = 0) override {
        std::vector<U8> data(sizeof(FwPacketDescriptorType) + pdu.bytes.size() + fill, 0xA5);
        const FwPacketDescriptorType descriptor = Fw::ComPacketType::FW_PACKET_FILE;
        // big-endian in the width of the type, as the framework serializes it
        for (FwSizeType i = 0; i < sizeof(FwPacketDescriptorType); i++) {
            data[sizeof(FwPacketDescriptorType) - 1 - i] =
                static_cast<U8>((static_cast<U64>(descriptor) >> (8 * i)) & 0xFF);
        }
        if (!pdu.bytes.empty()) {
            (void)::memcpy(&data[sizeof(FwPacketDescriptorType)], pdu.bytes.data(), pdu.bytes.size());
        }
        this->receiveRaw(pdu.channel, data);
    }

    //! Put `count` buffers on dataIn and dispatch nothing
    void burst(U8 channel, std::vector<U8>& data, U32 count) {
        for (U32 i = 0; i < count; i++) {
            Fw::Buffer buffer(data.data(), static_cast<FwSizeType>(data.size()));
            this->toDataIn(channel, buffer);
        }
    }

    //! Put `count` buffers on dataIn, then dispatch
    void flood(U8 channel, std::vector<U8>& data, U32 count) {
        const U32 returnedBefore = this->m_dataInReturned;
        this->burst(channel, data, count);
        this->derived().dispatchAll();
        this->returnSent();
        EXPECT_EQ(this->m_dataInReturned, returnedBefore + count) << "every buffer is returned once";
    }

    //! Call dataIn as a sender that holds a lock its return port takes, as Svc.FprimeRouter does
    void toDataIn(U8 channel, Fw::Buffer& buffer) {
        this->m_inDataIn = true;
        this->invoke_to_dataIn(channel, buffer);
        this->m_inDataIn = false;
    }

    //! Deliver a buffer to dataIn as is, and check that it is returned
    void receiveRaw(U8 channel, std::vector<U8>& data) {
        Fw::Buffer buffer(data.data(), static_cast<FwSizeType>(data.size()));
        const U32 returnedBefore = this->m_dataInReturned;
        this->toDataIn(channel, buffer);
        this->derived().dispatchAll();
        this->returnSent();
        ASSERT_EQ(this->m_dataInReturned, returnedBefore + 1) << "the received buffer is returned once";
        ASSERT_EQ(this->m_dataInReturnPort, static_cast<FwIndexType>(channel)) << "on the port of its channel";
        ASSERT_EQ(this->m_dataInReturnData, data.data());
        ASSERT_EQ(this->m_dataInReturnSize, static_cast<FwSizeType>(data.size()));
    }

    //! Forget the events, telemetry and command responses recorded so far: the histories are bounded
    void forget() { this->clearHistory(); }

    bool sendFile(U8 channel, EntityId destEid, Class cfdpClass, Keep keep, const char* src, const char* dst) override {
        this->clearHistory();
        this->sendCmd_SendFile(0, 0, channel, destEid, cfdpClass, keep, 0, Fw::CmdStringArg(src),
                               Fw::CmdStringArg(dst));
        this->derived().dispatchAll();
        return (this->cmdResponseHistory->size() == 1) &&
               (this->cmdResponseHistory->at(0).response == Fw::CmdResponse::OK);
    }

    bool cancel(U8 channel, TransactionSeq seqNum, EntityId srcEid) override {
        this->clearHistory();
        this->sendCmd_CancelTransaction(0, 0, channel, seqNum, srcEid);
        this->derived().dispatchAll();
        return (this->cmdResponseHistory->size() == 1) &&
               (this->cmdResponseHistory->at(0).response == Fw::CmdResponse::OK);
    }

    //! Number of buffers returned on dataInReturn
    U32 m_dataInReturned = 0;
    //! Number of those returned inside the sender's dataIn call, where the sender's lock is held
    U32 m_returnedInDataIn = 0;
    //! A dataIn call is in progress
    bool m_inDataIn = false;
    //! Port, data and size of the last buffer returned on dataInReturn
    FwIndexType m_dataInReturnPort = -1;
    //! Port of every buffer returned on dataInReturn
    std::vector<FwIndexType> m_dataInReturnPorts;
    const U8* m_dataInReturnData = nullptr;
    FwSizeType m_dataInReturnSize = 0;
    //! Size asked for in each bufferAllocate call that was not refused
    std::vector<FwSizeType> allocationSizes;
    //! Port of each bufferDeallocate call
    std::vector<FwIndexType> deallocatedOn;

  protected:
    Fw::Buffer from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) override {
        if (this->failAllocation) {
            return Fw::Buffer();
        }
        this->allocationSizes.push_back(size);
        this->buffersOutstanding++;
        if (this->shortAllocation) {
            return Fw::Buffer(new U8[size], size - 1, static_cast<U32>(portNum));
        }
        return Fw::Buffer(new U8[size], size, static_cast<U32>(portNum));
    }

    void from_bufferDeallocate_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override {
        ASSERT_GT(this->buffersOutstanding, 0U);
        ASSERT_EQ(fwBuffer.getContext(), static_cast<U32>(portNum)) << "a buffer returns on the port it came from";
        this->buffersOutstanding--;
        this->deallocatedOn.push_back(portNum);
        delete[] fwBuffer.getData();
    }

    void from_dataOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override {
        const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
        ASSERT_GT(fwBuffer.getSize(), descriptorSize);
        const U8* const data = fwBuffer.getData();
        // the descriptor fills the octets before the PDU, whatever the width of its type
        FwPacketDescriptorType descriptor = 0;
        ASSERT_EQ(fwBuffer.getDeserializer().deserializeTo(descriptor), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(descriptor, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
        U64 octets = 0;
        for (FwSizeType i = 0; i < descriptorSize; i++) {
            octets = (octets << 8) | data[i];
        }
        ASSERT_EQ(octets, static_cast<U64>(Fw::ComPacketType::FW_PACKET_FILE));
        Pdu pdu;
        pdu.channel = static_cast<U8>(portNum);
        pdu.bytes.assign(data + descriptorSize, data + fwBuffer.getSize());
        this->outbox.push_back(pdu);
        this->m_sent.push_back(fwBuffer);
        this->m_sentPort.push_back(portNum);
    }

    void from_dataInReturn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override {
        this->m_dataInReturned++;
        if (this->m_inDataIn) {
            this->m_returnedInDataIn++;
        }
        this->m_dataInReturnPort = portNum;
        this->m_dataInReturnPorts.push_back(portNum);
        this->m_dataInReturnData = fwBuffer.getData();
        this->m_dataInReturnSize = fwBuffer.getSize();
    }

    //! Return sent buffers through dataReturnIn, one at a time so the component queue does not fill
    void returnSent() {
        for (size_t i = 0; i < this->m_sent.size(); i++) {
            this->invoke_to_dataReturnIn(this->m_sentPort[i], this->m_sent[i]);
            this->derived().dispatchAll();
        }
        this->m_sent.clear();
        this->m_sentPort.clear();
    }

    Derived& derived() { return *static_cast<Derived*>(this); }

    NodeConfig m_config;
    Fw::MallocAllocator m_allocator;
    std::vector<Fw::Buffer> m_sent;
    std::vector<FwIndexType> m_sentPort;
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif
