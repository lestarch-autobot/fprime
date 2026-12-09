"""Planted faults for the APIDVAL plan (Svc.Ccsds.ApidSequenceValidator on Ref).

Loaded by ``fth`` through ``plan.json: helpers_module``. Each planted fault receives
``(test_id, command_name, args)`` and returns rewritten ``args`` (kind ``rewrite``) or a list of
``(command_name, args)`` to send instead (kind ``insert``). ``fails`` names, per test and verbatim,
the checks the fault must break. ``faults-menu.json`` is generated FROM these declarations
(``fth planted-faults-menu plan.json``) and is never hand-written.

No planted fault changes the last count a test sends on an APID: the validator resynchronises to the
last received count, so the expected count a later test relies on is the same with or without a fault. Every
window opens and closes with the plan's sentinel, VALIDATE(FW_PACKET_LOG, 0, 1); no fault touches it.
"""

import sys
from pathlib import Path

from fth.registry import planted_fault

# fth runs this file with only the plan's shared_stimulus packages importable; apidval_common.py lies beside it.
sys.path.insert(0, str(Path(__file__).resolve().parent))

from apid_sequence_common.names import MISMATCH, NO_OP_STRING, VALIDATE, VALIDATE_DONE, is_command  # noqa: E402
from apidval_common import rise  # noqa: E402  the one spelling of the plan's count check


@planted_fault("disturb_expected", applies_to=["L2-1"], cls="uut-state", kind="insert",
      mechanism="a VALIDATE(FW_PACKET_COMMAND, 9000, 1) is inserted after CMD_NO_OP_STRING(APIDVAL): the validator then expects 9001 on the command APID, so the injected count and the next real command are both mismatches",
      fails={"L2-1": [f"event {MISMATCH} count == 2", rise(0)]})
def disturb_expected(test_id, command_name, args):
    if test_id == "L2-1" and is_command(command_name, NO_OP_STRING) and args == ["APIDVAL"]:
        return [(command_name, args), (VALIDATE, ["FW_PACKET_COMMAND", 9000, 1])]
    return None


@planted_fault("no_gap", applies_to=["L2-2"], cls="stimulus",
      mechanism="VALIDATE(FW_PACKET_HAND, 105, 2) is sent as (FW_PACKET_HAND, 103, 2): the gap moves to the next command, reported as 107 against 105; the planned 105 against 103 does not occur",
      fails={"L2-2": [f"event {MISMATCH}(apid=FW_PACKET_HAND, received=105, expected=103) count == 1"]})
def no_gap(test_id, command_name, args):
    if test_id == "L2-2" and is_command(command_name, VALIDATE) and args[1] == 105:
        return [args[0], 103, args[2]]
    return args


@planted_fault("cross_apid", applies_to=["L2-4"], cls="stimulus",
      mechanism="VALIDATE(FW_PACKET_PARAM, 20, 1) is sent as (FW_PACKET_UNKNOWN, 20, 1): the gap lands on the other APID, which reports it and the return to 502, and FW_PACKET_PARAM reports 21 against 12",
      fails={"L2-4": [f"event {MISMATCH}(apid=FW_PACKET_PARAM, received=20, expected=12) count == 1",
                      f"event {MISMATCH}(apid=FW_PACKET_UNKNOWN) count == 0",
                      f"event {MISMATCH} count == 3", rise(1)]})
def cross_apid(test_id, command_name, args):
    if test_id == "L2-4" and is_command(command_name, VALIDATE) and args[0] == "FW_PACKET_PARAM" and args[1] == 20:
        return ["FW_PACKET_UNKNOWN", args[1], args[2]]
    return args


@planted_fault("wrap_break", applies_to=["L2-5"], cls="stimulus",
      mechanism="VALIDATE(FW_PACKET_DP, 16382, 3) is sent with length 2: the count 0 after the wrap is missing, so raw 32769 (low bits 1) is a second mismatch against expected 0",
      fails={"L2-5": [f"event {MISMATCH} count == 3", rise(1)]})
def wrap_break(test_id, command_name, args):
    if test_id == "L2-5" and is_command(command_name, VALIDATE) and args[1] == 16382:
        return [args[0], args[1], 2]
    return args


@planted_fault("disturb_file_expected", applies_to=["L5-1"], cls="uut-state", kind="insert",
      mechanism="a VALIDATE(FW_PACKET_FILE, 9000, 1) is inserted after the second in-order run: the validator expects 9001 on the file APID, so the injected count and the next run's first count are both mismatches",
      fails={"L5-1": [f"event {MISMATCH} count == 2", rise(0), f"event {VALIDATE_DONE}(apid=FW_PACKET_FILE) count == 4"]})
def disturb_file_expected(test_id, command_name, args):
    if test_id == "L5-1" and is_command(command_name, VALIDATE) and args[0] == "FW_PACKET_FILE" and args[1] == 3050:
        return [(command_name, args), (VALIDATE, ["FW_PACKET_FILE", 9000, 1])]
    return None
