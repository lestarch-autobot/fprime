"""Planted faults for the APIDGEN plan (Svc.Ccsds.ApidSequenceGenerator on Ref).

Loaded by ``fth`` through ``plan.json: helpers_module``. Each planted fault receives
``(test_id, command_name, args)`` and returns rewritten ``args`` (kind ``rewrite``) or a list of
``(command_name, args)`` to send instead (kind ``insert``). ``fails`` names, per test and verbatim,
the checks the fault must break. ``faults-menu.json`` is generated FROM these declarations
(``fth planted-faults-menu plan.json``) and is never hand-written.

Checks of later tests on an APID a fault touches judge joins or values recomputed from
``commands.jsonl``, so no planted fault ripples to another test.
"""
from fth.registry import planted_fault

DONE = "apidSequenceTester.RequestDone"
REQUEST = "apidSequenceTester.REQUEST"
VALIDATE = "apidSequenceTester.VALIDATE"
CONSECUTIVE = "downlink counts on {} in the link capture are consecutive modulo 16384 over the window (check function over link_counts evidence)"


def _is(command_name, short):
    return command_name == short or command_name.endswith("." + short)


@planted_fault("request_other_apid", applies_to=["L2-1"], cls="stimulus",
      mechanism="REQUEST(FW_PACKET_HAND, 4) is sent as (FW_PACKET_UNKNOWN, 4): the counts 1 to 4 of FW_PACKET_HAND are never issued and FW_PACKET_UNKNOWN answers 0 to 3",
      fails={"L2-1": [f"event {DONE}(apid=FW_PACKET_HAND, length=4, first=1, last=4, breaks=0) count == 1"]})
def request_other_apid(test_id, command_name, args):
    if test_id == "L2-1" and _is(command_name, REQUEST) and args[1] == 4:
        return ["FW_PACKET_UNKNOWN", args[1]]
    return args


@planted_fault("extra_request", applies_to=["L2-2"], cls="uut-state", kind="insert",
      mechanism="a REQUEST(FW_PACKET_PARAM, 1) is inserted before REQUEST(FW_PACKET_PARAM, 2): the generator's next count for that APID is one further on, so the planned request answers 4 to 5",
      fails={"L2-2": [f"event {DONE}(apid=FW_PACKET_PARAM, length=2, first=3, last=4, breaks=0) count == 1"]})
def extra_request(test_id, command_name, args):
    if test_id == "L2-2" and _is(command_name, REQUEST) and args == ["FW_PACKET_PARAM", 2]:
        return [(REQUEST, ["FW_PACKET_PARAM", 1]), (command_name, args)]
    return None


@planted_fault("short_wrap", applies_to=["L2-4"], cls="stimulus",
      mechanism="REQUEST(FW_PACKET_IDLE, 16383) is sent with length 16380: the next three counts are 16380 to 16382 and the wrap is never reached",
      fails={"L2-4": [f"event {DONE}(apid=FW_PACKET_IDLE, length=16383, first=0, last=16382, breaks=0) count == 1",
                      f"event {DONE}(apid=FW_PACKET_IDLE, length=3, first=16383, last=1, breaks=0) count == 1",
                      f"t(event {DONE}(apid=FW_PACKET_IDLE, length=16383)) - t({REQUEST} sent) <= 5 s"]})
def short_wrap(test_id, command_name, args):
    if test_id == "L2-4" and _is(command_name, REQUEST) and args[1] == 16383:
        return [args[0], 16380]
    return args


@planted_fault("steal_file_count", applies_to=["L5-1"], cls="uut-state", kind="insert",
      mechanism="a REQUEST(FW_PACKET_FILE, 1) is inserted after the second VALIDATE while the file is being downlinked: the generator issues one file count to the helper, so the downlinked file packets skip one count",
      fails={"L5-1": [CONSECUTIVE.format("FW_PACKET_FILE"), CONSECUTIVE.format("every downlinked APID")]})
def steal_file_count(test_id, command_name, args):
    if test_id == "L5-1" and _is(command_name, VALIDATE) and args[1] == 3050:
        return [(command_name, args), (REQUEST, ["FW_PACKET_FILE", 1])]
    return None
