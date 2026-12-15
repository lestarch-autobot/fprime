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
    CFCFDP_UT_EVENT(EngineInfo)
    CFCFDP_UT_EVENT(EngineDebug)
    CFCFDP_UT_EVENT(EngineEventsSuppressed)
    CFCFDP_UT_EVENT(EngineInitFailed)
    CFCFDP_UT_EVENT(ConfigUnsupported)
    CFCFDP_UT_EVENT(RxIncompleteFileKept)
    CFCFDP_UT_EVENT(RxBufferDropped)

    U32 n_BuffersExhausted() const { return this->eventsSize_BuffersExhausted; }
    U32 n_EngineNotReady() const { return this->eventsSize_EngineNotReady; }
    U32 n_events() const { return this->eventsSize; }

    auto& fileDone() { return *this->fromPortHistory_fileDoneOut; }
    auto& pings() { return *this->fromPortHistory_pingOut; }

    //! Latest ChannelTelemetry of a channel
    ChannelTelemetry telemetry(U8 channel) {
        EXPECT_GT(this->tlmHistory_ChannelTelemetry->size(), 0U);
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
        return (this->cmdResponseHistory->size() == (before + 1)) ? this->cmdResponseHistory->at(before).response
                                                                  : Fw::CmdResponse(Fw::CmdResponse::BUSY);
    }

    Fw::CmdResponse sendFileCmd(U8 channel,
                                EntityId dest,
                                Class cfdpClass,
                                Keep keep,
                                const char* src,
                                const char* dst) {
        return this->command([&]() {
            this->sendCmd_SendFile(0, 0, channel, dest, cfdpClass, keep, 0, Fw::CmdStringArg(src),
                                   Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse playbackCmd(U8 channel,
                                EntityId dest,
                                Class cfdpClass,
                                Keep keep,
                                const char* src,
                                const char* dst) {
        return this->command([&]() {
            this->sendCmd_PlaybackDirectory(0, 0, channel, dest, cfdpClass, keep, 0, Fw::CmdStringArg(src),
                                            Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse
    pollCmd(U8 channel, U8 pollId, EntityId dest, Class cfdpClass, U32 interval, const char* src, const char* dst) {
        return this->command([&]() {
            this->sendCmd_PollDirectory(0, 0, channel, pollId, dest, cfdpClass, 0, interval, Fw::CmdStringArg(src),
                                        Fw::CmdStringArg(dst));
        });
    }
    Fw::CmdResponse stopPollCmd(U8 channel, U8 pollId) {
        return this->command([&]() { this->sendCmd_StopPollDirectory(0, 0, channel, pollId); });
    }
    Fw::CmdResponse flowCmd(U8 channel, Flow flow) {
        return this->command([&]() { this->sendCmd_SetChannelFlow(0, 0, channel, flow); });
    }
    Fw::CmdResponse suspendResumeCmd(U8 channel, TransactionSeq seq, EntityId eid, SuspendResume action) {
        return this->command([&]() { this->sendCmd_SuspendResumeTransaction(0, 0, channel, seq, eid, action); });
    }
    Fw::CmdResponse cancelCmd(U8 channel, TransactionSeq seq, EntityId eid) {
        return this->command([&]() { this->sendCmd_CancelTransaction(0, 0, channel, seq, eid); });
    }
    Fw::CmdResponse abandonCmd(U8 channel, TransactionSeq seq, EntityId eid) {
        return this->command([&]() { this->sendCmd_AbandonTransaction(0, 0, channel, seq, eid); });
    }
    Fw::CmdResponse resetCountersCmd(U8 channel) {
        return this->command([&]() { this->sendCmd_ResetCounters(0, 0, channel); });
    }

    Svc::SendFileResponse fileIn(const char* src, const char* dst, U32 offset = 0, U32 length = 0) {
        return this->invoke_to_fileIn(0, Fw::String(src), Fw::String(dst), offset, length);
    }

    void ping(U32 key) {
        this->invoke_to_pingIn(0, key);
        this->dispatchAll();
    }

    //! Change the channel configuration parameter as a ground parameter set does
    Fw::CmdResponse setChannels(const NodeConfig& config) {
        this->paramSet_ChannelConfig(config.channels(), Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_ChannelConfig(0, 0); });
    }
    Fw::CmdResponse setLocalEid(EntityId eid) {
        this->paramSet_LocalEid(eid, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_LocalEid(0, 0); });
    }
    Fw::CmdResponse setRxCrcCalcBytesPerCycle(U32 bytes) {
        this->paramSet_RxCrcCalcBytesPerCycle(bytes, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_RxCrcCalcBytesPerCycle(0, 0); });
    }
    Fw::CmdResponse setChunkSize(U32 size) {
        this->paramSet_OutgoingFileChunkSize(size, Fw::ParamValid::VALID);
        return this->command([&]() { this->paramSend_OutgoingFileChunkSize(0, 0); });
    }
    Fw::CmdResponse setFileInDefaults(U8 channel, EntityId dest, Class cfdpClass, Keep keep) {
        this->paramSet_FileInDefaultChannel(channel, Fw::ParamValid::VALID);
        this->paramSet_FileInDefaultDestEntityId(dest, Fw::ParamValid::VALID);
        this->paramSet_FileInDefaultClass(cfdpClass, Fw::ParamValid::VALID);
        this->paramSet_FileInDefaultKeep(keep, Fw::ParamValid::VALID);
        (void)this->command([&]() { this->paramSend_FileInDefaultChannel(0, 0); });
        (void)this->command([&]() { this->paramSend_FileInDefaultDestEntityId(0, 0); });
        (void)this->command([&]() { this->paramSend_FileInDefaultClass(0, 0); });
        return this->command([&]() { this->paramSend_FileInDefaultKeep(0, 0); });
    }

    using CfCfdpManagerTester::receiveRaw;
    using CfCfdpManagerTester::setTestTime;
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif
