// ======================================================================
// \title  Unit.hpp
// \brief  CfCfdpManager under test, with the histories and commands the tests read and send
// ======================================================================
#ifndef SVC_CCSDS_CFCFDPMANAGER_TEST_UNIT_HPP
#define SVC_CCSDS_CFCFDPMANAGER_TEST_UNIT_HPP

#include <Svc/Ccsds/CfCfdpManager/test/ut/CfCfdpManagerTester.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

#define CFCFDP_UT_EVENT(name)              \
    auto& ev_##name() {                    \
        return *this->eventHistory_##name; \
    }

class Unit : public CfCfdpManagerTester {
  public:
    enum : U32 { COMMAND_SEQUENCE = 0x5EC };

    explicit Unit(const NodeConfig& config) : CfCfdpManagerTester(config) {}

    CFCFDP_UT_EVENT(InvalidChannel)
    CFCFDP_UT_EVENT(TxFileQueued)
    CFCFDP_UT_EVENT(UnsupportedSendFileArguments)
    CFCFDP_UT_EVENT(SendFileInitiateFail)
    CFCFDP_UT_EVENT(PlaybackInitiated)
    CFCFDP_UT_EVENT(PollDirInitiated)
    CFCFDP_UT_EVENT(PollDirStopped)
    CFCFDP_UT_EVENT(PollDirBusy)
    CFCFDP_UT_EVENT(PollDirNotActive)
    CFCFDP_UT_EVENT(SetFlowState)
    CFCFDP_UT_EVENT(InvalidChannelPoll)
    CFCFDP_UT_EVENT(InvalidPollInterval)
    CFCFDP_UT_EVENT(RxDestPathRejected)
    CFCFDP_UT_EVENT(RxFileTooLarge)
    CFCFDP_UT_EVENT(TxFileTooLarge)
    CFCFDP_UT_EVENT(TxFileTransferCompleted)
    CFCFDP_UT_EVENT(TxFileTransferFailed)
    CFCFDP_UT_EVENT(RxFileTransferCompleted)
    CFCFDP_UT_EVENT(RxFileTransferFailed)
    CFCFDP_UT_EVENT(PlaybackSourcePathTooLong)
    CFCFDP_UT_EVENT(PlaybackDestinationPathTooLong)
    CFCFDP_UT_EVENT(TransactionSuspended)
    CFCFDP_UT_EVENT(TransactionResumed)
    CFCFDP_UT_EVENT(TransactionCanceled)
    CFCFDP_UT_EVENT(TransactionAbandoned)
    CFCFDP_UT_EVENT(TransactionNotFound)
    CFCFDP_UT_EVENT(ResetCounters)
    CFCFDP_UT_EVENT(EngineError)
#include <Svc/Ccsds/CfCfdpManager/test/ut/EngineEventAccessors.inc>
    //! Number of events of the engine's type ERROR, typed or forwarded as text
    U32 engineErrors() { return this->typedEngineErrors() + static_cast<U32>(this->ev_EngineError().size()); }
    CFCFDP_UT_EVENT(EngineInfo)
    CFCFDP_UT_EVENT(EngineDebug)
    CFCFDP_UT_EVENT(EngineEventsSuppressed)
    CFCFDP_UT_EVENT(EngineInitFailed)
    CFCFDP_UT_EVENT(ConfigUnsupported)
    CFCFDP_UT_EVENT(RxIncompleteFileKept)
    CFCFDP_UT_EVENT(RxBufferDropped)
    CFCFDP_UT_EVENT(EngineNotReady)
    CFCFDP_UT_EVENT(ChannelEntityMismatch)

#define CFCFDP_UT_TLM(name) \
    auto& tlm_##name() { return *this->tlmHistory_##name; }
    CFCFDP_UT_TLM(PRM_LOCAL_EID)
    CFCFDP_UT_TLM(PRM_OUTGOING_FILE_CHUNK_SIZE)
    CFCFDP_UT_TLM(PRM_RX_CRC_CALC_BYTES_PER_CYCLE)
    CFCFDP_UT_TLM(PRM_POST_INACTIVITY_SEND_RETRIES)
    CFCFDP_UT_TLM(PRM_FILE_IN_DEFAULT_CHANNEL)
    CFCFDP_UT_TLM(PRM_FILE_IN_DEFAULT_DEST_ENTITY_ID)
    CFCFDP_UT_TLM(PRM_FILE_IN_DEFAULT_CLASS)
    CFCFDP_UT_TLM(PRM_FILE_IN_DEFAULT_KEEP)
    CFCFDP_UT_TLM(PRM_FILE_IN_DEFAULT_PRIORITY)
    CFCFDP_UT_TLM(PRM_CHANNEL_CONFIG)

    U32 n_BuffersExhausted() const { return this->eventsSize_BuffersExhausted; }
    U32 n_EngineNotReady() const { return static_cast<U32>(this->eventHistory_EngineNotReady->size()); }
    U32 n_events() const { return this->eventsSize; }

    auto& responses() { return *this->cmdResponseHistory; }
    U32 n_ChannelTelemetry() const { return static_cast<U32>(this->tlmHistory_ChannelTelemetry->size()); }
    auto& fileDone() { return *this->fromPortHistory_fileDoneOut; }
    auto& announced() { return *this->fromPortHistory_fileAnnounce; }
    auto& pings() { return *this->fromPortHistory_pingOut; }

    //! Latest ChannelTelemetry of a channel
    ChannelTelemetry telemetry(U8 channel) {
        EXPECT_GT(this->tlmHistory_ChannelTelemetry->size(), 0U);
        if (this->tlmHistory_ChannelTelemetry->size() == 0) {
            return ChannelTelemetry();
        }
        return this->tlmHistory_ChannelTelemetry->at(this->tlmHistory_ChannelTelemetry->size() - 1).arg[channel];
    }

    void clear() { this->clearHistory(); }

    //! Dispatch a command sent by `send` and return its response
    template <class Send>
    Fw::CmdResponse command(Send send) {
        const U32 before = static_cast<U32>(this->cmdResponseHistory->size());
        send();
        this->dispatchAll();
        EXPECT_EQ(this->cmdResponseHistory->size(), before + 1);
        if (this->cmdResponseHistory->size() == (before + 1)) {
            EXPECT_EQ(this->cmdResponseHistory->at(before).cmdSeq, static_cast<U32>(COMMAND_SEQUENCE));
        }
        return (this->cmdResponseHistory->size() == (before + 1)) ? this->cmdResponseHistory->at(before).response
                                                                  : Fw::CmdResponse(Fw::CmdResponse::BUSY);
    }

    Fw::CmdResponse sendFileCmd(U8 channel,
                                EntityId dest,
                                Class cfdpClass,
                                Keep keep,
                                const char* src,
                                const char* dst) {
        // a longer name would be cut and the test would fail for another reason
        EXPECT_LT(::strlen(src), static_cast<size_t>(Fw::CmdStringArg::STRING_SIZE)) << src;
        EXPECT_LT(::strlen(dst), static_cast<size_t>(Fw::CmdStringArg::STRING_SIZE)) << dst;
        return this->command([&]() {
            this->sendCmd_SendFile(0, COMMAND_SEQUENCE, channel, dest, cfdpClass, keep, 0, Fw::CmdStringArg(src),
                                   Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse playbackCmd(U8 channel,
                                EntityId dest,
                                Class cfdpClass,
                                Keep keep,
                                const char* src,
                                const char* dst,
                                U8 priority = 0) {
        return this->command([&]() {
            this->sendCmd_PlaybackDirectory(0, COMMAND_SEQUENCE, channel, dest, cfdpClass, keep, priority,
                                            Fw::CmdStringArg(src), Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse pollCmd(U8 channel,
                            U8 pollId,
                            EntityId dest,
                            Class cfdpClass,
                            U32 interval,
                            const char* src,
                            const char* dst,
                            U8 priority = 0) {
        return this->command([&]() {
            this->sendCmd_PollDirectory(0, COMMAND_SEQUENCE, channel, pollId, dest, cfdpClass, priority, interval,
                                        Fw::CmdStringArg(src), Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse stopPollCmd(U8 channel, U8 pollId) {
        return this->command([&]() { this->sendCmd_StopPollDirectory(0, COMMAND_SEQUENCE, channel, pollId); });
    }
    Fw::CmdResponse flowCmd(U8 channel, Flow flow) {
        return this->command([&]() { this->sendCmd_SetChannelFlow(0, COMMAND_SEQUENCE, channel, flow); });
    }
    Fw::CmdResponse suspendResumeCmd(U8 channel, TransactionSeq seq, EntityId eid, SuspendResume action) {
        return this->command(
            [&]() { this->sendCmd_SuspendResumeTransaction(0, COMMAND_SEQUENCE, channel, seq, eid, action); });
    }
    Fw::CmdResponse cancelCmd(U8 channel, TransactionSeq seq, EntityId eid) {
        return this->command([&]() { this->sendCmd_CancelTransaction(0, COMMAND_SEQUENCE, channel, seq, eid); });
    }
    Fw::CmdResponse abandonCmd(U8 channel, TransactionSeq seq, EntityId eid) {
        return this->command([&]() { this->sendCmd_AbandonTransaction(0, COMMAND_SEQUENCE, channel, seq, eid); });
    }
    Fw::CmdResponse resetCountersCmd(U8 channel) {
        return this->command([&]() { this->sendCmd_ResetCounters(0, COMMAND_SEQUENCE, channel); });
    }

    Svc::SendFileResponse fileIn(const char* src, const char* dst, U32 offset = 0, U32 length = 0) {
        return this->invoke_to_fileIn(0, Fw::String(src), Fw::String(dst), offset, length);
    }

    //! Queue a cycle, a returned buffer, a command and a ping, and dispatch nothing
    void queueCycleCommandAndPing() {
        this->invoke_to_run(0, 0);
        Fw::Buffer sent = this->from_bufferAllocate_handler(0, 16);
        this->invoke_to_dataReturnIn(0, sent);
        this->sendCmd_SetChannelFlow(0, COMMAND_SEQUENCE, 0, Flow::NOT_FROZEN);
        this->invoke_to_pingIn(0, 1);
    }
    //! Queue `count` pings and dispatch nothing
    void queuePings(U32 count) {
        for (U32 i = 0; i < count; i++) {
            this->invoke_to_pingIn(0, i);
        }
    }
    //! Queue a cycle and dispatch nothing
    void queueCycle() { this->invoke_to_run(0, 0); }
    void ping(U32 key) {
        this->invoke_to_pingIn(0, key);
        this->dispatchAll();
    }

    //! Change the channel configuration parameter as a ground parameter set does
    Fw::CmdResponse setChannels(const NodeConfig& config) {
        this->paramSet_ChannelConfig(config.channels(), Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_ChannelConfig(0, COMMAND_SEQUENCE); });
    }
    //! Change the channel bindings as a ground parameter set does
    Fw::CmdResponse setPeers(const std::map<U8, EntityId>& bound) {
        this->paramSet_ChannelPeers(peersOf(bound), Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_ChannelPeers(0, COMMAND_SEQUENCE); });
    }
    Fw::CmdResponse setLocalEid(EntityId eid) {
        this->paramSet_LocalEid(eid, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_LocalEid(0, COMMAND_SEQUENCE); });
    }
    Fw::CmdResponse setRxCrcCalcBytesPerCycle(U32 bytes) {
        this->paramSet_RxCrcCalcBytesPerCycle(bytes, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_RxCrcCalcBytesPerCycle(0, COMMAND_SEQUENCE); });
    }
    Fw::CmdResponse setPostInactivitySendRetries(U8 retries) {
        this->paramSet_PostInactivitySendRetries(retries, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_PostInactivitySendRetries(0, COMMAND_SEQUENCE); });
    }
    Fw::CmdResponse setFileInDefaultPriority(U8 priority) {
        this->paramSet_FileInDefaultPriority(priority, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_FileInDefaultPriority(0, COMMAND_SEQUENCE); });
    }
    Fw::CmdResponse sendFilePriorityCmd(U8 channel,
                                        EntityId dest,
                                        Class cfdpClass,
                                        U8 priority,
                                        const char* src,
                                        const char* dst) {
        return this->command([&]() {
            this->sendCmd_SendFile(0, COMMAND_SEQUENCE, channel, dest, cfdpClass, Keep::KEEP, priority,
                                   Fw::CmdStringArg(src), Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse setChunkSize(U32 size) {
        this->paramSet_OutgoingFileChunkSize(size, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_OutgoingFileChunkSize(0, COMMAND_SEQUENCE); });
    }
    Fw::CmdResponse setFileInDefaults(U8 channel, EntityId dest, Class cfdpClass, Keep keep) {
        this->paramSet_FileInDefaultChannel(channel, Fw::ParamValid::VALID);
        this->paramSet_FileInDefaultDestEntityId(dest, Fw::ParamValid::VALID);
        this->paramSet_FileInDefaultClass(cfdpClass, Fw::ParamValid::VALID);
        this->paramSet_FileInDefaultKeep(keep, Fw::ParamValid::VALID);
        (void)this->command([&]() { this->paramSend_FileInDefaultChannel(0, COMMAND_SEQUENCE); });
        (void)this->command([&]() { this->paramSend_FileInDefaultDestEntityId(0, COMMAND_SEQUENCE); });
        (void)this->command([&]() { this->paramSend_FileInDefaultClass(0, COMMAND_SEQUENCE); });
        return this->command([&]() { this->paramSend_FileInDefaultKeep(0, COMMAND_SEQUENCE); });
    }

    using CfCfdpManagerTester::receiveRaw;
    using CfCfdpManagerTester::setTestTime;
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif
