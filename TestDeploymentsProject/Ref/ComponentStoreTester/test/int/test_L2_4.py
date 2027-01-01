"""FileComponentStore system test L2-4 (plan.json): Held store: supersede and load the held value (client 0, 64 bytes)."""

import pytest


@pytest.mark.req("SVC-FCS-005", "SVC-FCS-026", "SVC-FCS-044")
def test_L2_4(window, send, bench, check, require):
    with window(26, 27):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE_STORE_LOAD", [0, 5, 0x4444, 64, 0x4001, 0x4002])
        bench.wait_event("storeTester.StoreDone", 5)
        bench.wait_event("storeTester.StoreDone", 5, min_new=2)
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=0, record=5, status=SUPERSEDED, seed=0x4001) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=5, status=OK, size=64, seed=0x4002, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=5, status=OK, size=64, seed=0x4002, "
            "mismatches=0) precedes event storeTester.StoreDone(client=0, record=5, status=OK, seed=0x4002)"
        )
        check(
            "event storeTester.StoreDone(client=0, record=5, status=OK, seed=0x4002) count == 1"
        )
