"""fault_reference.py:

Helpers shared by the FaultReference integration tests: where the build installs the deployment and its response
sequences, the instance names of the components under test, and sequence compilation.
"""

import subprocess
from pathlib import Path

DEPLOYMENT_SOURCE = Path(__file__).parent.parent.parent
# Installed deployment: build-artifacts/<platform>/FaultReference, where the build places bin/FaultReference and bin/fault-seq
INSTALLED = sorted(
    (DEPLOYMENT_SOURCE.parent / "build-artifacts").glob("*/FaultReference")
)
BINARY_DIRECTORY = (
    INSTALLED[0] if INSTALLED else DEPLOYMENT_SOURCE.parent / "build-artifacts"
) / "bin"
SEQUENCE_DIRECTORY = BINARY_DIRECTORY / "fault-seq"
STEPS = ["RESET_COUNT_SEQUENCE", "ACKNOWLEDGE_SEQUENCE"]

# One excursion takes COUNT_THRESHOLD + SYSTEM_ERROR_THRESHOLD cycles (14 s at 1 Hz) plus the response countdown and
# two sequences; allow generous margin for a loaded test machine
EXCURSION_TIMEOUT = 60


def missing_response_sequences():
    """List the response sequences that the build did not install where the deployment reads them from"""
    return [
        str(SEQUENCE_DIRECTORY / f"{step}.seq")
        for step in STEPS
        if not (SEQUENCE_DIRECTORY / f"{step}.seq").is_file()
    ]


def names(fprime_test_api):
    """Resolve the deployment instance names of the fault manager, sequence responder, and counter"""
    return (
        fprime_test_api.get_mnemonic("Svc.FaultProtection.FaultManager"),
        fprime_test_api.get_mnemonic("Svc.FaultProtection.SequenceResponder"),
        fprime_test_api.get_mnemonic("FaultReference.MonitoredCounter"),
    )


def reboot_responder_name(fprime_test_api):
    """Resolve the deployment instance name of the reboot responder"""
    return fprime_test_api.get_mnemonic("Svc.FaultProtection.RebootResponder")


def compile_sequence(fprime_test_api, source, destination):
    """Compile a sequence source with fprime-seqgen into the given destination"""
    result = subprocess.run(
        [
            "fprime-seqgen",
            "--dictionary",
            str(fprime_test_api.dictionaries.dictionary_path),
            str(source),
            str(destination),
        ]
    )
    assert result.returncode == 0, f"Failed to compile {source}"
