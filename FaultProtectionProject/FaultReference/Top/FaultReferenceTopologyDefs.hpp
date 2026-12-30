// ======================================================================
// \title  FaultReferenceTopologyDefs.hpp
// \brief required header file containing the required definitions for the topology autocoder
//
// \copyright
// Copyright 2026, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================
#ifndef FAULTREFERENCE_FAULTREFERENCETOPOLOGYDEFS_HPP
#define FAULTREFERENCE_FAULTREFERENCETOPOLOGYDEFS_HPP

#include "FaultReference/Top/FppConstantsAc.hpp"

// Subtopology PingEntries includes
#include "Svc/Subtopologies/CdhCore/PingEntries.hpp"
#include "Svc/Subtopologies/ComCcsds/PingEntries.hpp"
#include "Svc/Subtopologies/FileHandling/PingEntries.hpp"

// SubtopologyTopologyDefs includes
#include "Svc/FaultProtection/Subtopology/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/CdhCore/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/ComCcsds/SubtopologyTopologyDefs.hpp"
#include "Svc/Subtopologies/FileHandling/SubtopologyTopologyDefs.hpp"

/**
 * \brief required ping constants
 *
 * Each constant specifies how many missed pings are allowed before a WARNING_HI/FATAL event is triggered. In this
 * deployment a ping FATAL is handled as the FATAL_OCCURRED fault.
 */
namespace PingEntries {
namespace FaultReference_rateGroup1Comp {
enum { WARN = 3, FATAL = 5 };
}
namespace FaultReference_rateGroup2Comp {
enum { WARN = 3, FATAL = 5 };
}
namespace FaultReference_rateGroup3Comp {
enum { WARN = 3, FATAL = 5 };
}
namespace FaultReference_fpSeq {
enum { WARN = 3, FATAL = 5 };
}
}  // namespace PingEntries

// Definitions are placed within a namespace named after the deployment
namespace FaultReference {

/**
 * \brief required type definition to carry state
 *
 * The topology autocoder requires an object that carries state with the name `FaultReference::TopologyState`. This
 * deployment specifies hostname and port fields, which are derived by command line inputs.
 */
struct TopologyState {
    const char* hostname = nullptr;                          //!< Hostname for TCP communication
    U16 port = 0;                                            //!< Port for TCP communication
    CdhCore::SubtopologyState cdhCore;                       //!< Subtopology state for CdhCore
    ComCcsds::SubtopologyState comCcsds;                     //!< Subtopology state for ComCcsds
    FileHandling::SubtopologyState fileHandling;             //!< Subtopology state for FileHandling
    Svc::FaultProtection::SubtopologyState faultProtection;  //!< Subtopology state for FaultProtection
};

namespace PingEntries = ::PingEntries;
}  // namespace FaultReference

#endif
