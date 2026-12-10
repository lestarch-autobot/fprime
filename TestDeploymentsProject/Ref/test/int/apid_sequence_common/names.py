"""Names used by both the APIDVAL and the APIDGEN plan: commands, events, channels and check names."""

# Commands by the full name the ground system sends; events and channels by the name the checks use
VALIDATE = "Ref.apidSequenceTester.VALIDATE"
VALIDATE_STEP = "Ref.apidSequenceTester.VALIDATE_STEP"
REQUEST = "Ref.apidSequenceTester.REQUEST"
NO_OP = "CdhCore.cmdDisp.CMD_NO_OP"
VERSION = "CdhCore.version.VERSION"
SEND_FILE = "FileHandling.fileDownlink.SendFile"
VALIDATE_DONE = "apidSequenceTester.ValidateDone"
REQUEST_DONE = "apidSequenceTester.RequestDone"
MISMATCH = "apidSequenceValidator.SequenceCountMismatch"
MISMATCH_COUNT = "apidSequenceValidator.MismatchCount"
REPORTING_ENABLED = "apidSequenceValidator.ReportingEnabled"
SET_REPORTING = "ComCcsds.apidSequenceValidator.SET_REPORTING"
REPORTING_SET = "apidSequenceValidator.ReportingSet"
TEST_CMD_1 = "CdhCore.cmdDisp.CMD_TEST_CMD_1"

#: Name of the check that the downlink counts of one APID (or of every downlinked APID) are consecutive.
CONSECUTIVE = "downlink counts on {} in the link capture are consecutive modulo 16384 over the window (check function over link_counts evidence)"


def is_command(command_name, short):
    """True when ``command_name`` is ``short``, with or without a deployment prefix."""
    return command_name == short or command_name.endswith("." + short)


#: Name of the check that the uplink counts of the command APID are consecutive.
UPLINK_CONSECUTIVE = "uplink FW_PACKET_COMMAND counts in the link capture are consecutive modulo 16384 (check function over link_counts evidence)"
#: Name of the required predicate that the counts were validated while file packets were being generated.
FILE_OVERLAP = ("every VALIDATE or REQUEST on FW_PACKET_FILE has at least 5 downlink FW_PACKET_FILE packets before its uplink packet and "
                "at least 5 after its done-event packet in the link capture (check function over link_counts evidence)")
#: The tester commands that predicate judges, each with the event that ends it.
FILE_COMMANDS = ((VALIDATE, VALIDATE_DONE), (REQUEST, REQUEST_DONE))
#: Name of the check that the image is the build the manifest names.
VERSIONS = "version payloads == manifest describe (check function: FrameworkVersion/ProjectVersion text equal repos[].describe; 40-char truncation applies)"

#: The APIDVAL plan's sentinel: VALIDATE(FW_PACKET_LOG, 0, 1), one mismatch of 0 against 1
SENTINEL_APID = "FW_PACKET_LOG"


def rise(n):
    """Name of the plan's count check of a window whose test makes `n` mismatches."""
    return (f"MismatchCount rises by {n + 1} from its first to its last sample of the window: {n} from the test and 1 "
            "from the closing sentinel (check function; fewer than 2 samples is a failure)")


def reporting(value):
    """Name of the plan's check of the ReportingEnabled channel in a window that sends SET_REPORTING."""
    return (f"the last ReportingEnabled sample of the window is {value} (check function; with ReportingSet in the "
            "window, no sample is a failure)")


def sentinels_done(k):
    """Name of the required predicate of a window that sends `k` sentinels: the helper made every sentinel call."""
    return f"event {VALIDATE_DONE}(apid={SENTINEL_APID}, first=0, length=1) count == {k}"


def reqs(component, numbers):
    """Requirement ids of `component` from their numbers, as in reqs("ApidSequenceValidator", "002 014")."""
    return [f"REQ-{component}-{n}" for n in numbers.split()]
