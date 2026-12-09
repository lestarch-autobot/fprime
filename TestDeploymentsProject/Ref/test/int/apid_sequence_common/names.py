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
MISMATCH = "ComCcsds.apidSequenceValidator.SequenceCountMismatch"
MISMATCH_COUNT = "ComCcsds.apidSequenceValidator.MismatchCount"
REPORTING_ENABLED = "ComCcsds.apidSequenceValidator.ReportingEnabled"
SET_REPORTING = "ComCcsds.apidSequenceValidator.SET_REPORTING"
REPORTING_SET = "ComCcsds.apidSequenceValidator.ReportingSet"
NO_OP_STRING = "CdhCore.cmdDisp.CMD_NO_OP_STRING"

#: Name of the check that the downlink counts of one APID (or of every downlinked APID) are consecutive.
CONSECUTIVE = "downlink counts on {} in the link capture are consecutive modulo 16384 over the window (check function over link_counts evidence)"


def is_command(command_name, short):
    """True when ``command_name`` is ``short``, with or without a deployment prefix."""
    return command_name == short or command_name.endswith("." + short)


#: Name of the check that the uplink counts of the command APID are consecutive.
UPLINK_CONSECUTIVE = "uplink FW_PACKET_COMMAND counts in the link capture are consecutive modulo 16384 (check function over link_counts evidence)"
#: Name of the check that file packets were downlinked while counts were validated on the file APID.
FILE_OVERLAP = "at least 20 downlink FW_PACKET_FILE packets lie between the first and the last ValidateDone (check function over link_counts evidence)"
#: Name of the check that file packets were still downlinked after the last validated count.
FILE_AFTER = "at least 5 downlink FW_PACKET_FILE packets follow the last ValidateDone (check function over link_counts evidence)"
#: Name of the check that the image is the build the manifest names.
VERSIONS = "version payloads == manifest describe (check function: FrameworkVersion/ProjectVersion text equal repos[].describe; 40-char truncation applies)"


def reqs(component, numbers):
    """Requirement ids of `component` from their numbers, as in reqs("ApidSequenceValidator", "002 014")."""
    return [f"REQ-{component}-{n}" for n in numbers.split()]
