module Ref {

  @ Test component: reports the upcoming rows of an attached sequence scheduler, read through its query port
  passive component SeqQueryReporter {

    @ Query of the attached scheduler
    output port queryOut: Svc.SeqSchedulerQuery

    @ Query positions 0 to count - 1 in order, stopping at the first invalid reply; one UpcomingRow event per valid
    @ reply, then one QueryDone event. count is not limited: the events of one command must fit the event queue of
    @ the deployment
    sync command QUERY_UPCOMING(
      count: FwSizeType @< Number of positions to query
    )

    @ Valid reply to a query
    event UpcomingRow(
      position: FwSizeType @< Position queried, 0 being the soonest
      timeDue: Fw.TimeValue @< Time due returned
      fileName: string size FileNameStringSize @< Sequence file returned
    ) \
      severity activity high format "Upcoming row at position {}: due at {}: sequence {}"

    @ End of a QUERY_UPCOMING command
    event QueryDone(
      found: FwSizeType @< Number of valid replies
      requested: FwSizeType @< Number of positions asked for
    ) \
      severity activity high format "Query done: {} upcoming rows found of {} requested"

    time get port timeCaller
    command reg port cmdRegOut
    command recv port cmdIn
    command resp port cmdResponseOut
    text event port logTextOut
    event port logOut
  }
}
