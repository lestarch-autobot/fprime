"""FileComponentStore system test L5-3 (plan.json): Record never stored."""

import pytest


@pytest.mark.req("SVC-FCS-018", "SVC-FCS-022", "SVC-FCS-038")
def test_L5_3(window, send, bench, check, require):
    with window(54, 55):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.LOAD", [1, 7, 0x5555, 64, 0x8004])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check("event fileComponentStore.RecordNotFound(client=1, record=7) count == 1")
        check(
            "event storeTester.LoadDone(client=1, record=7, status=NOT_FOUND, size=0, seed=0x8004, "
            "mismatches=0) count == 1"
        )
        check("delta(fileComponentStore.RequestsFailed) == 1")
