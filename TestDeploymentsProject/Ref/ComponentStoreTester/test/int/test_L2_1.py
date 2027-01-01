"""FileComponentStore system test L2-1 (plan.json): Store then load one record."""

import pytest


@pytest.mark.req("SVC-FCS-001", "SVC-FCS-002", "SVC-FCS-003", "SVC-FCS-037")
def test_L2_1(window, send, bench, check, require):
    with window(20, 21):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [0, 1, 0x1111, 64, 0x1001])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.LOAD", [0, 1, 0x1111, 64, 0x1001])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=0, record=1, status=OK, seed=0x1001) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x1001, "
            "mismatches=0) count == 1"
        )
        check("delta(fileComponentStore.StoresCompleted) == 1")
        check("delta(fileComponentStore.LoadsCompleted) == 1")
