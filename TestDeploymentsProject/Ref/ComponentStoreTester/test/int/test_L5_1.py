"""FileComponentStore system test L5-1 (plan.json): One copy damaged on disk."""

import pytest


@pytest.mark.req("SVC-FCS-009")
def test_L5_1(window, send, bench, check, require):
    with window(50, 51):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [1, 1, 0x5555, 64, 0x8001])
        bench.wait_event("storeTester.StoreDone", 5)
        bench.action("corrupt_c1_r1_a")
        send("storeTester.LOAD", [1, 1, 0x5555, 64, 0x8001])
        send("storeTester.STORE", [1, 1, 0x5555, 64, 0x8002])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.LOAD", [1, 1, 0x5555, 64, 0x8002])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event fileComponentStore.RecordCopyInvalid(client=1, record=1, copy=A, defect=CRC) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=1, status=OK, size=64, seed=0x8001, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=1, status=OK, size=64, seed=0x8002, "
            "mismatches=0) count == 1"
        )
