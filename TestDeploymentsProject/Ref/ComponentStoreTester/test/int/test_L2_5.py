"""FileComponentStore system test L2-5 (plan.json): Held store: supersede and load the held value (client 1, 4096 bytes)."""

import pytest


@pytest.mark.req("SVC-FCS-005", "SVC-FCS-026", "SVC-FCS-044")
def test_L2_5(window, send, bench, check, require):
    with window(28, 29):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE_STORE_LOAD", [1, 5, 0x4444, 4096, 0x4101, 0x4102])
        bench.wait_event("storeTester.StoreDone", 5)
        bench.wait_event("storeTester.StoreDone", 5, min_new=2)
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=1, record=5, status=SUPERSEDED, seed=0x4101) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=5, status=OK, size=4096, seed=0x4102, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=5, status=OK, size=4096, seed=0x4102, "
            "mismatches=0) precedes event storeTester.StoreDone(client=1, record=5, status=OK, seed=0x4102)"
        )
        check(
            "event storeTester.StoreDone(client=1, record=5, status=OK, seed=0x4102) count == 1"
        )
