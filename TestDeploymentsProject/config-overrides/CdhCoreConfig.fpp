module CdhCoreConfig {
    #Base ID for the CdhCore Subtopology, all components are offsets from this base ID
    constant BASE_ID = 0x01000000
    
    module QueueSizes {
        constant cmdDisp     = 10
        # The only line that differs from the subtopology default (events = 10).
        # One schedule tick that runs a two-command sequence logs 13 events before the event
        # manager's thread runs: the scheduler's own, bounded per tick (SeqScheduler SDD section 3.6.1),
        # and those of the sequencer and the command dispatcher for the commands of the sequence.
        # The default of 10 dropped one of them.
        constant events      = 30
        constant tlmSend     = 10
        constant $health     = 25
    }
    

    module StackSizes {
        constant cmdDisp     = 64 * 1024
        constant events      = 64 * 1024
        constant tlmSend     = 64 * 1024
    }

    module Priorities {
        constant cmdDisp     = 35
        constant $health     = 24
        constant events      = 23
        constant tlmSend     = 22

    }

    module CpuAffinities {
        constant cmdDisp     = Os.TASK_DEFAULT
        constant events      = Os.TASK_DEFAULT
        constant tlmSend     = Os.TASK_DEFAULT
    }
}
