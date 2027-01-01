"""FileComponentStore system test L0-1 (plan.json): Image identity."""


def test_L0_1(window, send, bench, check, require):
    with window(10, 11):
        require("STD")
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        send("version.VERSION", ["ALL"])
        bench.wait_samples("fileComponentStore.StoresCompleted", 2)
        check("ABS")
