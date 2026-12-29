// ======================================================================
// \title  SubtopologyTopologyDefs.hpp
// \brief subtopology definitions header
//
// ======================================================================
#ifndef FaultProtection_SubtopologyTopologyDefs_hpp
#define FaultProtection_SubtopologyTopologyDefs_hpp

namespace Svc {
namespace FaultProtection {
struct SubtopologyState {};

struct TopologyState {
    SubtopologyState fp;
};
}  // namespace FaultProtection
}  // namespace Svc
#endif  // FaultProtection_SubtopologyTopologyDefs_hpp
