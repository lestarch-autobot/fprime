module Svc {
module FaultProtection {

    @ Test-only component hosting a MonitorMachine instance so that the state machine can be unit tested
    queued component MonitorMachineHarness {

        @ Monitor state machine under test
        state machine instance monitorMachine: MonitorMachine

    }

}
}
