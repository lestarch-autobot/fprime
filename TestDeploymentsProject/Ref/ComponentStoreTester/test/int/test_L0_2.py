"""FileComponentStore system test L0-2 (plan.json): Marker round trip."""


def test_L0_2(window, send, bench, check, require):
    with window(12, 13):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
