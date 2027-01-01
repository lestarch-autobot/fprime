"""FileComponentStore system test L2-2 (plan.json): Largest record and one byte over."""

import pytest


@pytest.mark.req("SVC-FCS-001", "SVC-FCS-002", "SVC-FCS-041")
def test_L2_2(window, send, bench, check, require):
    with window(22, 23):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [0, 2, 0x2222, 4096, 0x2002])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.LOAD", [0, 2, 0x2222, 4096, 0x2002])
        send("storeTester.STORE", [0, 3, 0x2222, 4097, 0x2003])
        send("storeTester.LOAD", [0, 3, 0x2222, 4097, 0x2003])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=0, record=2, status=OK, seed=0x2002) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=2, status=OK, size=4096, seed=0x2002, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.StoreDone(client=0, record=3, status=TOO_LARGE, seed=0x2003) count == 1"
        )
        check(
            "event fileComponentStore.RequestRejected(client=0, record=3, status=TOO_LARGE) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=3, status=NOT_FOUND, size=0, seed=0x2003, "
            "mismatches=0) count == 1"
        )
