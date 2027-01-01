"""FileComponentStore system test L5-4 (plan.json): Wrong type tag and short buffer."""

import pytest


@pytest.mark.req("SVC-FCS-022", "SVC-FCS-041")
def test_L5_4(window, send, bench, check, require):
    with window(56, 57):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.STORE", [1, 0, 0x5555, 64, 0x8005])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.LOAD", [1, 0, 0x5556, 64, 0x8005])
        send("storeTester.LOAD", [1, 0, 0x5555, 63, 0x8005])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.LoadDone(client=1, record=0, status=TAG_MISMATCH, size=0, seed=0x8005, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=0, status=BUFFER_TOO_SMALL, size=0, seed=0x8005, "
            "mismatches=0) count == 1"
        )
        check(
            "event fileComponentStore.RequestRejected(client=1, record=0, status=TAG_MISMATCH) count == 1"
        )
        check(
            "event fileComponentStore.RequestRejected(client=1, record=0, status=BUFFER_TOO_SMALL) count == 1"
        )
