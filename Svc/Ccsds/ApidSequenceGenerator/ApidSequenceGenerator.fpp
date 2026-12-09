module Svc {
module Ccsds {
    @ Issues the Packet Sequence Count of outgoing Space Packets, per APID
    passive component ApidSequenceGenerator {

        @ Port to request the next sequence count for a given APID; the sequenceCount argument is unused
        guarded input port getApidSeqCountIn: Ccsds.ApidSequenceCount

    }
}
}
