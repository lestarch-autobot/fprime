{
  "max_count": 2,
  "knobs": [
    {
      "name": "erase_before_load",
      "class": "uut-state",
      "applies_to": [
        "L2-2",
        "L5-1"
      ],
      "fails": {
        "L2-2": [
          "event storeTester.LoadDone(client=0, record=2, status=OK, size=4096, seed=0x2002, mismatches=0) count == 1"
        ],
        "L5-1": [
          "event storeTester.LoadDone(client=1, record=1, status=OK, size=64, seed=0x8001, mismatches=0) count == 1",
          "event fileComponentStore.RecordCopyInvalid(client=1, record=1, copy=A, defect=CRC) count == 1"
        ]
      },
      "mechanism": "ERASE_RECORD of the record is inserted before its first LOAD",
      "kind": "insert",
      "ripples_to": {}
    },
    {
      "name": "load_short",
      "class": "stimulus",
      "applies_to": [
        "L2-3",
        "L6-2"
      ],
      "fails": {
        "L2-3": [
          "event storeTester.LoadDone(client=0, record=4, status=OK, size=128, seed=0x3001, mismatches=0) count == 1",
          "delta(fileComponentStore.LoadsCompleted) == 2"
        ],
        "L6-2": [
          "event storeTester.LoadDone(client=1, record=4, status=OK, size=128, seed=0x3002, mismatches=0) count == 1"
        ]
      },
      "mechanism": "the LOAD capacity is one byte short, so the load completes BUFFER_TOO_SMALL",
      "kind": "rewrite",
      "ripples_to": {}
    },
    {
      "name": "load_wrong_seed",
      "class": "harness-expectation",
      "applies_to": [
        "L2-1",
        "L3-1"
      ],
      "fails": {
        "L2-1": [
          "event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x1001, mismatches=0) count == 1"
        ],
        "L3-1": [
          "event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, mismatches=0) count == 1"
        ]
      },
      "mechanism": "LOAD is sent with seed+1: the tester compares against another pattern and reports that seed",
      "kind": "rewrite",
      "ripples_to": {}
    }
  ],
  "tests_covered": [
    "L2-1",
    "L2-2",
    "L2-3",
    "L3-1",
    "L5-1",
    "L6-2"
  ]
}
