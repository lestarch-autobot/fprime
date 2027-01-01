"""FileComponentStore system test L3-2 (plan.json): Process kill while re-storing (64 bytes)."""

import pytest


@pytest.mark.req("SVC-FCS-008")
def test_L3_2(window, send, bench, check, require):
    with window(34, 35):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [1, 6, 0x6666, 64, 0x6003])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE", [0, 6, 0x6666, 64, 0x6001])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE_ALTERNATE", [0, 6, 0x6666, 64, 0x6001, 0x6002, 1000000])
        check("ABS")
        check(
            "event storeTester.StoreDone(client=1, record=6, status=OK, seed=0x6003) count == 1"
        )
        check("event storeTester.StoreAlternateDone count == 0")
    with window(35, 36):
        require("both markers present")
        bench.action("kill_restart")
        bench.wait_event("storeTester.Started", 30)
        check("ABS")
        check("event storeTester.StoreAlternateDone count == 0")
    with window(36, 37):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.LOAD", [1, 6, 0x6666, 64, 0x6003])
        send("storeTester.LOAD_EITHER", [0, 6, 0x6666, 64, 0x6001, 0x6002])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.LoadDone(client=1, record=6, status=OK, size=64, seed=0x6003, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadEitherDone(client=0, record=6, status=OK, size=64, mismatches=0) count == 1"
        )
