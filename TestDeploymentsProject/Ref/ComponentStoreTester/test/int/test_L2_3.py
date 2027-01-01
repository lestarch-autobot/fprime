"""FileComponentStore system test L2-3 (plan.json): Two clients, same record number."""

import pytest


@pytest.mark.req("SVC-FCS-003", "SVC-FCS-037")
def test_L2_3(window, send, bench, check, require):
    with window(24, 25):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [0, 4, 0x3333, 128, 0x3001])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE", [1, 4, 0x3333, 128, 0x3002])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.LOAD", [0, 4, 0x3333, 128, 0x3001])
        send("storeTester.LOAD", [1, 4, 0x3333, 128, 0x3002])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=0, record=4, status=OK, seed=0x3001) count == 1"
        )
        check(
            "event storeTester.StoreDone(client=1, record=4, status=OK, seed=0x3002) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=4, status=OK, size=128, seed=0x3001, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=4, status=OK, size=128, seed=0x3002, "
            "mismatches=0) count == 1"
        )
        check("delta(fileComponentStore.StoresCompleted) == 2")
        check("delta(fileComponentStore.LoadsCompleted) == 2")
