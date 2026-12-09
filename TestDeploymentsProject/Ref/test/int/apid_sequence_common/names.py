"""Names used by both the APIDVAL and the APIDGEN plan: commands, events, channels and check names."""

VALIDATE = "apidSequenceTester.VALIDATE"
VALIDATE_STEP = "apidSequenceTester.VALIDATE_STEP"
REQUEST = "apidSequenceTester.REQUEST"
VALIDATE_DONE = "apidSequenceTester.ValidateDone"
REQUEST_DONE = "apidSequenceTester.RequestDone"
MISMATCH = "ComCcsds.apidSequenceValidator.SequenceCountMismatch"
MISMATCH_COUNT = "ComCcsds.apidSequenceValidator.MismatchCount"
REPORTING_ENABLED = "ComCcsds.apidSequenceValidator.ReportingEnabled"
SET_REPORTING = "ComCcsds.apidSequenceValidator.SET_REPORTING"
NO_OP_STRING = "CdhCore.cmdDisp.CMD_NO_OP_STRING"

#: Name of the check that the downlink counts of one APID (or of every downlinked APID) are consecutive.
CONSECUTIVE = "downlink counts on {} in the link capture are consecutive modulo 16384 over the window (check function over link_counts evidence)"


def is_command(command_name, short):
    """True when ``command_name`` is ``short``, with or without a deployment prefix."""
    return command_name == short or command_name.endswith("." + short)
