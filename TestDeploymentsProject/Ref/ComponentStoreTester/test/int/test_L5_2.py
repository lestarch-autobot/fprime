"""FileComponentStore system test L5-2 (plan.json): Both copies damaged on disk."""

import pytest


@pytest.mark.req("SVC-FCS-009", "SVC-FCS-022", "SVC-FCS-038")
def test_L5_2(window, send, bench, check, require):
    with window(52, 53):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [1, 2, 0x5555, 64, 0x8003])
        bench.wait_event("storeTester.StoreDone", 5)
        bench.action("corrupt_c1_r2_a")
        bench.action("corrupt_c1_r2_b")
        send("storeTester.LOAD", [1, 2, 0x5555, 64, 0x8003])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event fileComponentStore.RecordCorrupt(client=1, record=2, defectA=CRC, defectB=CRC) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=2, status=CORRUPT, size=0, seed=0x8003, "
            "mismatches=0) count == 1"
        )
        check("delta(fileComponentStore.RequestsFailed) == 1")
