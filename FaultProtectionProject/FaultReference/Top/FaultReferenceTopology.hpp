// ======================================================================
// \title  FaultReferenceTopology.hpp
// \brief header file containing the topology instantiation definitions
//
// \copyright
// Copyright 2026, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================
#ifndef FAULTREFERENCE_FAULTREFERENCETOPOLOGY_HPP
#define FAULTREFERENCE_FAULTREFERENCETOPOLOGY_HPP
// Included for access to FaultReference::TopologyState and FaultReference::ConfigObjects::pingEntries
#include <FaultReference/Top/FaultReferenceTopologyDefs.hpp>
#include <Fw/Time/TimeInterval.hpp>

namespace FaultReference {
/**
 * \brief initialize and run the F´ topology
 *
 * Initializes, configures, connects, and starts the components of the topology.
 *
 * \param state: object shuttling CLI arguments (hostname, port) needed to construct the topology
 */
void setupTopology(const TopologyState& state);

/**
 * \brief teardown the F´ topology
 *
 * Stops and joins the component tasks and releases the resources acquired by setupTopology.
 *
 * \param state: state object provided to setupTopology
 */
void teardownTopology(const TopologyState& state);

/**
 * \brief cycle the rate groups; blocks until stopRateGroups is called
 *
 * \param interval: the interval to cycle at
 */
void startRateGroups(const Fw::TimeInterval& interval);

/**
 * \brief stop the rate groups, returning from startRateGroups
 */
void stopRateGroups();

}  // namespace FaultReference
#endif
