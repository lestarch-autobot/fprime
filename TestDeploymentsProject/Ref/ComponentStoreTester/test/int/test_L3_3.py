"""FileComponentStore system test L3-3 (plan.json): Process kill while re-storing (4096 bytes)."""

import pytest


@pytest.mark.req("SVC-FCS-008")
def test_L3_3(window, send, bench, check, require):
    with window(38, 39):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [1, 3, 0x6666, 4096, 0x7003])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE", [0, 7, 0x6666, 4096, 0x7001])
        bench.wait_event("storeTester.StoreDone", 5)
        send(
            "storeTester.STORE_ALTERNATE", [0, 7, 0x6666, 4096, 0x7001, 0x7002, 1000000]
        )
        check("ABS")
        check(
            "event storeTester.StoreDone(client=1, record=3, status=OK, seed=0x7003) count == 1"
        )
        check("event storeTester.StoreAlternateDone count == 0")
    with window(39, 40):
        require("both markers present")
        bench.action("kill_restart")
        bench.wait_event("storeTester.Started", 30)
        check("ABS")
        check("event storeTester.StoreAlternateDone count == 0")
    with window(40, 41):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.LOAD", [1, 3, 0x6666, 4096, 0x7003])
        send("storeTester.LOAD_EITHER", [0, 7, 0x6666, 4096, 0x7001, 0x7002])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.LoadDone(client=1, record=3, status=OK, size=4096, seed=0x7003, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadEitherDone(client=0, record=7, status=OK, size=4096, mismatches=0) count == 1"
        )
