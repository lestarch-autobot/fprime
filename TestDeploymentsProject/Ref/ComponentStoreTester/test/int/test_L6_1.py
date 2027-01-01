"""FileComponentStore system test L6-1 (plan.json): Rejected requests change nothing."""

import pytest


@pytest.mark.req("SVC-FCS-041")
def test_L6_1(window, send, bench, check, require):
    with window(60, 61):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [0, 0, 0x1111, 64, 0x9000])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE", [0, 8, 0x1111, 64, 0x9001])
        send("storeTester.LOAD", [0, 8, 0x1111, 64, 0x9001])
        send("fileComponentStore.ERASE_RECORD", [8, 0])
        send("fileComponentStore.ERASE_RECORD", [0, 8])
        send("fileComponentStore.ERASE_ALL", [0])
        send("storeTester.LOAD", [0, 0, 0x1111, 64, 0x9000])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.StoreDone(client=0, record=8, status=INVALID_RECORD, seed=0x9001) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=0, record=8, status=INVALID_RECORD, size=0, seed=0x9001, "
            "mismatches=0) count == 1"
        )
        check(
            "event fileComponentStore.StoreRejected(client=0, record=8, status=INVALID_RECORD) count == 1"
        )
        check(
            "event fileComponentStore.LoadRejected(client=0, record=8, status=INVALID_RECORD) count == 1"
        )
        check("event fileComponentStore.EraseInvalid(client=8, record=0) count == 1")
        check("event fileComponentStore.EraseInvalid(client=0, record=8) count == 1")
        check("event fileComponentStore.EraseAllKeyInvalid(key=0x0) count == 1")
        check(
            "event storeTester.LoadDone(client=0, record=0, status=OK, size=64, seed=0x9000, "
            "mismatches=0) count == 1"
        )
        check("delta(fileComponentStore.StoresCompleted) == 1")
