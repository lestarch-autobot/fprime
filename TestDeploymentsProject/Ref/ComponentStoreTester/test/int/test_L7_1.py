"""FileComponentStore system test L7-1 (plan.json): Erase, then a known final image read outside the store."""

import pytest


@pytest.mark.req("SVC-FCS-009", "SVC-FCS-032")
def test_L7_1(window, send, bench, check, require, fth_plan):
    with window(70, 71):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("storeTester.LOAD", [1, 4, 0x3333, 128, 0x3002])
        send("fileComponentStore.ERASE_RECORD", [1, 4])
        send("storeTester.LOAD", [1, 4, 0x3333, 128, 0x3002])
        send("fileComponentStore.ERASE_ALL", [0x45524153])
        send("storeTester.LOAD", [1, 1, 0x5555, 64, 0x8002])
        send("storeTester.STORE", [0, 0, 0x7777, 256, 0xF1F1])
        bench.wait_event("storeTester.StoreDone", 5)
        send("storeTester.STORE", [1, 0, 0x7777, 256, 0xF2F2])
        bench.wait_event("storeTester.StoreDone", 5)
        bench.action("read_store_files")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
        check(
            "event storeTester.LoadDone(client=1, record=4, status=OK, size=128, seed=0x3002, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.LoadDone(client=1, record=4, status=NOT_FOUND, size=0, seed=0x3002, "
            "mismatches=0) count == 1"
        )
        check("event fileComponentStore.AllErased(failures=0) count == 1")
        check(
            "event storeTester.LoadDone(client=1, record=1, status=NOT_FOUND, size=0, seed=0x8002, "
            "mismatches=0) count == 1"
        )
        check(
            "event storeTester.StoreDone(client=0, record=0, status=OK, seed=0xF1F1) count == 1"
        )
        check(
            "event storeTester.StoreDone(client=1, record=0, status=OK, seed=0xF2F2) count == 1"
        )
        check(
            "the record directory holds exactly c0_r0.a, c0_r0.b, c1_r0.a, c1_r0.b, "
            "each a valid record file of the known data",
            fth_plan.registry.helpers["final_image"],
        )
