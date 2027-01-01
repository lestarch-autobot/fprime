"""FileComponentStore system test L6-2 (plan.json): Erase one record."""

import pytest


@pytest.mark.req("SVC-FCS-018", "SVC-FCS-032")
def test_L6_2(window, send, bench, check, require):
    with window(62, 63):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.LOAD", [0, 4, 0x3333, 128, 0x3001])
        send("fileComponentStore.ERASE_RECORD", [0, 4])
        send("storeTester.LOAD", [0, 4, 0x3333, 128, 0x3001])
        send("storeTester.LOAD", [1, 4, 0x3333, 128, 0x3002])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.LoadDone(client=0, record=4, status=OK, size=128, seed=0x3001, "
            "mismatches=0) count == 1"
        )
        check("event fileComponentStore.RecordErased(client=0, record=4) count == 1")
        check(
            "event storeTester.LoadDone(client=0, record=4, status=NOT_FOUND, size=0, seed=0x3001, "
            "mismatches=0) count == 1"
        )
        check("event fileComponentStore.RecordNotFound(client=0, record=4) count == 1")
        check(
            "event storeTester.LoadDone(client=1, record=4, status=OK, size=128, seed=0x3002, "
            "mismatches=0) count == 1"
        )
