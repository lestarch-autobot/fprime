"""FileComponentStore system test L3-1 (plan.json): Record survives a restart."""

import pytest


@pytest.mark.req("SVC-FCS-005", "SVC-FCS-008")
def test_L3_1(window, send, bench, check, require):
    with window(30, 31):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [0, 1, 0x1111, 64, 0x5001])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE", [0, 1, 0x1111, 64, 0x5002])
        bench.wait_event("storeTester.StoreDone", 5)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=0, record=1, status=OK, seed=0x5001) count == 1"
        )
        check(
            "event storeTester.StoreDone(client=0, record=1, status=OK, seed=0x5002) count == 1"
        )
    with window(31, 32):
        require("both markers present")
        bench.action("restart")
        bench.wait_event("storeTester.Started", 30)
        check("ABS")
    with window(32, 33):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.LOAD", [0, 1, 0x1111, 64, 0x5002])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, "
            "mismatches=0) count == 1"
        )
