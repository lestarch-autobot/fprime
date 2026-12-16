"""test_cf_cfdp_manager.py:

Integration tests of CfCfdpManager for any deployment that holds two CFDP entities wired to each other, such as a
cross-wired pair. They use only the interface CfCfdpManager shares with CfdpManager, so they also run against
CfdpManager and against a pair of one of each; CfdpManager refuses to send an empty file (CFCFDP_ZERO_LENGTH).

Environment (defaults in parentheses):
    CFCFDP_SENDER    instance name of the sending entity (cfdpA)
    CFCFDP_RECEIVER  instance name of the receiving entity (cfdpB)
    CFCFDP_DEST_EID  entity ID of the receiving entity (43)
    CFCFDP_ZERO_LENGTH  0 when the sender is a CfdpManager: the empty file is not sent (1)
    CFCFDP_NUM_CHANNELS  number of channels of the sending entity (2)
    CFCFDP_DIR       directory the flight software can read and write, also writable by this test (default: a temporary directory made for the run); with the 14 characters of the longest file name it must fit a command string argument of the deployment (FW_CMD_STRING_MAX_SIZE)
"""

import atexit
import os
import shutil
import tempfile
import time
import zlib
from pathlib import Path

import pytest

SENDER = os.environ.get("CFCFDP_SENDER", "cfdpA")
RECEIVER = os.environ.get("CFCFDP_RECEIVER", "cfdpB")
DEST_EID = int(os.environ.get("CFCFDP_DEST_EID", "43"))
SIZES = (
    [0, 1, 65536] if os.environ.get("CFCFDP_ZERO_LENGTH", "1") != "0" else [1, 65536]
)
if "CFCFDP_DIR" in os.environ:
    DIRECTORY = Path(os.environ["CFCFDP_DIR"])
else:
    # a directory of this run only, removed when it ends
    DIRECTORY = Path(tempfile.mkdtemp(prefix="cfi_"))
    atexit.register(shutil.rmtree, DIRECTORY, ignore_errors=True)
TRANSFER_TIMEOUT = 120
NUM_CHANNELS = int(os.environ.get("CFCFDP_NUM_CHANNELS", "2"))


def make_source(name, size):
    """Write a source file with a content that depends on its name and return its path"""
    DIRECTORY.mkdir(parents=True, exist_ok=True)
    path = DIRECTORY / name
    seed = zlib.crc32(name.encode())
    path.write_bytes(bytes(((seed + 31 * i) >> (i % 7)) & 0xFF for i in range(size)))
    return path


def destination(name):
    """Path of a destination that does not exist"""
    path = DIRECTORY / name
    if path.exists():
        path.unlink()
    return path


def transfer(api, cfdp_class, channel, size):
    """Send one file from SENDER to RECEIVER and check both completion events and the stored file"""
    tag = f"c{cfdp_class[-1]}_{channel}_{size}"
    source = make_source(f"{tag}.src", size)
    dest = destination(f"{tag}.dst")
    api.clear_histories()
    api.send_and_assert_command(
        f"{SENDER}.SendFile",
        [channel, DEST_EID, cfdp_class, "KEEP", 0, str(source), str(dest)],
        timeout=10,
    )
    # of this transfer: the completion of an earlier send can still be on its way to the ground
    of_this_file = [None, None, None, str(source), None, None, None]
    sent = api.get_event_pred(f"{SENDER}.TxFileTransferCompleted", of_this_file)
    received = api.get_event_pred(f"{RECEIVER}.RxFileTransferCompleted", of_this_file)
    tx = api.await_event(sent, start=0, timeout=TRANSFER_TIMEOUT)
    rx = api.await_event(received, start=0, timeout=TRANSFER_TIMEOUT)
    assert tx is not None, "the sender reported no completion"
    assert rx is not None, "the receiver reported no completion"
    for event in (tx, rx):
        args = [arg.val for arg in event.get_args()]
        assert args[0] == cfdp_class
        assert args[3] == str(source)
        assert args[4] == DEST_EID
        assert args[5] == str(dest)
        assert args[6] == size
    assert dest.read_bytes() == source.read_bytes()
    assert source.exists(), "KEEP leaves the source file"
    failures = [
        event
        for event in api.get_event_test_history().retrieve()
        if event.get_template().get_name()
        in ("TxFileTransferFailed", "RxFileTransferFailed")
    ]
    assert not failures, failures


@pytest.mark.parametrize("cfdp_class", ["CLASS_1", "CLASS_2"])
@pytest.mark.parametrize("channel", range(NUM_CHANNELS))
def test_transfer(fprime_test_api, cfdp_class, channel):
    """A file of several PDUs is transferred in each class on each channel"""
    transfer(fprime_test_api, cfdp_class, channel, 5000)


@pytest.mark.parametrize("size", SIZES)
def test_transfer_sizes(fprime_test_api, size):
    """An empty file (see CFCFDP_ZERO_LENGTH), a one-octet file and a file of many PDUs are transferred acknowledged"""
    transfer(fprime_test_api, "CLASS_2", 0, size)


def test_missing_source_fails_once(fprime_test_api):
    """A send of a file that does not exist is reported failed and sends nothing to the peer"""
    api = fprime_test_api
    source = DIRECTORY / "absent.src"
    if source.exists():
        source.unlink()
    api.clear_histories()
    api.send_and_assert_command(
        f"{SENDER}.SendFile",
        [
            0,
            DEST_EID,
            "CLASS_2",
            "KEEP",
            0,
            str(source),
            str(destination("absent.dst")),
        ],
        timeout=10,
    )
    failed = api.assert_event(f"{SENDER}.TxFileTransferFailed", timeout=30)
    assert str(source) in [arg.val for arg in failed.get_args()]
    time.sleep(5)
    api.assert_event_count(1, f"{SENDER}.TxFileTransferFailed")
    api.assert_event_count(0, f"{RECEIVER}.RxFileTransferCompleted")
    api.assert_event_count(0, f"{RECEIVER}.RxFileTransferFailed")
    # the channel still transfers
    transfer(api, "CLASS_2", 0, 981)


def assert_command_failed(api, response):
    """Check that the command dispatcher reported the last command as failed with the response"""
    names = [
        name
        for name in api.pipeline.dictionaries.event_name
        if name.endswith(".OpCodeError")
    ]
    assert len(names) == 1, names
    event = api.assert_event(names[0], timeout=10)
    assert str(event.get_args()[1].val) == response


def test_invalid_channel_is_rejected(fprime_test_api):
    """A command for a channel that does not exist fails validation with InvalidChannel"""
    api = fprime_test_api
    api.clear_histories()
    api.send_command(
        f"{SENDER}.SendFile",
        [NUM_CHANNELS, DEST_EID, "CLASS_1", "KEEP", 0, "/tmp/a", "/tmp/b"],
    )
    event = api.assert_event(f"{SENDER}.InvalidChannel", timeout=10)
    assert [arg.val for arg in event.get_args()] == [NUM_CHANNELS, NUM_CHANNELS]
    assert_command_failed(api, "VALIDATION_ERROR")
    api.assert_event_count(0, f"{SENDER}.TxFileQueued")


def test_unknown_transaction_is_reported(fprime_test_api):
    """Cancel of a transaction that does not exist reports TransactionNotFound"""
    api = fprime_test_api
    api.clear_histories()
    api.send_command(f"{SENDER}.CancelTransaction", [0, 0x7FFFFFF0, DEST_EID])
    event = api.assert_event(f"{SENDER}.TransactionNotFound", timeout=10)
    assert [arg.val for arg in event.get_args()] == [0x7FFFFFF0, DEST_EID]
    assert_command_failed(api, "EXECUTION_ERROR")


def test_flow_freeze_holds_a_send(fprime_test_api):
    """A frozen channel sends nothing; the send completes after the thaw"""
    api = fprime_test_api
    source = make_source("frozen.src", 3000)
    dest = destination("frozen.dst")
    api.clear_histories()
    api.send_and_assert_command(f"{SENDER}.SetChannelFlow", [0, "FROZEN"], timeout=10)
    api.send_and_assert_command(f"{SENDER}.ResetCounters", [0xFF], timeout=10)
    try:
        api.send_and_assert_command(
            f"{SENDER}.SendFile",
            [0, DEST_EID, "CLASS_2", "KEEP", 0, str(source), str(dest)],
            timeout=10,
        )
        api.send_and_assert_command(f"{RECEIVER}.ResetCounters", [0xFF], timeout=10)
        time.sleep(8)
        api.assert_event_count(0, f"{RECEIVER}.RxFileTransferCompleted")
        assert not dest.exists()
        # nothing of the send arrived: a transfer that is only slow would have delivered PDUs
        api.clear_histories()
        receiver = api.assert_telemetry(
            f"{RECEIVER}.ChannelTelemetry", timeout=10
        ).get_val()
        assert receiver[0]["recvPdu"] == 0
        sender = api.assert_telemetry(
            f"{SENDER}.ChannelTelemetry", timeout=10
        ).get_val()
        assert sender[0]["sentPdu"] == 0
    finally:
        api.send_and_assert_command(
            f"{SENDER}.SetChannelFlow", [0, "NOT_FROZEN"], timeout=10
        )
    completed = api.assert_event(
        f"{RECEIVER}.RxFileTransferCompleted", timeout=TRANSFER_TIMEOUT
    )
    names = [arg.val for arg in completed.get_args()]
    assert str(source) in names and str(dest) in names
    assert dest.read_bytes() == source.read_bytes()
    # the sender ends a Class 2 send some cycles after the receiver has stored the file
    api.assert_event(
        f"{SENDER}.TxFileTransferCompleted",
        [None, None, None, str(source), None, None, None],
        start=0,
        timeout=TRANSFER_TIMEOUT,
    )


def test_telemetry_counts_a_transfer(fprime_test_api):
    """ChannelTelemetry counts the PDUs of a transfer after ResetCounters"""
    api = fprime_test_api
    api.send_and_assert_command(f"{SENDER}.ResetCounters", [0xFF], timeout=10)
    api.send_and_assert_command(f"{RECEIVER}.ResetCounters", [0xFF], timeout=10)
    transfer(api, "CLASS_2", 0, 5000)
    time.sleep(3)
    api.clear_histories()
    sender = api.assert_telemetry(f"{SENDER}.ChannelTelemetry", timeout=10).get_val()
    receiver = api.assert_telemetry(
        f"{RECEIVER}.ChannelTelemetry", timeout=10
    ).get_val()
    # Metadata, File Data, EOF and the ACK of FIN leave the sender; ACK of EOF and FIN arrive
    assert sender[0]["sentFileDataBytes"] == 5000
    assert sender[0]["sentPdu"] >= 4
    assert sender[0]["recvPdu"] >= 2
    assert receiver[0]["recvFileDataBytes"] == 5000
    assert receiver[0]["recvPdu"] >= 4
    assert receiver[0]["recvErrors"] == 0
    if NUM_CHANNELS > 1:
        assert sender[1]["sentPdu"] == 0
