// ======================================================================
// \title  FaultReferenceTopology.cpp
// \brief cpp file containing the topology instantiation code
//
// \copyright
// Copyright 2026, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================
// Provides access to autocoded functions
#include <FaultReference/Top/FaultReferenceTopologyAc.hpp>

// Necessary project-specified types
#include <Fw/Time/TimeInterval.hpp>
#include <Fw/Types/FileNameString.hpp>
#include <Fw/Types/MallocAllocator.hpp>

// Allows easy reference to objects in FPP/autocoder required namespaces
using namespace FaultReference;

// Size of the buffer the fault response sequencer loads sequences into
static constexpr FwSizeType SEQUENCER_BUFFER_SIZE = 5 * 1024;
// Directory holding fault response sequences (<directory>/<step name>.seq), relative to the working directory. The
// build compiles FaultReference/sequences/ into bin/fault-seq, so the deployment is run from its bin directory (as
// fprime-gds does). The directory is deployment-owned and is not the file-uplink destination; a flight deployment
// uses a directory only it can write.
// Kept short: CmdSequencer bounds "<directory>/<step>.seq" to FW_CMD_STRING_MAX_SIZE (40) characters
static const char* const FAULT_SEQUENCE_DIRECTORY = "fault-seq";
// Interval the asserting thread is parked after a FATAL before the abort fallback; covers the response countdown
// (2 s), the reboot delay (one 0.5 Hz tick), and downlink of the announcement
static const Fw::TimeInterval FATAL_FALLBACK_DELAY(20, 0);
// Rate group 2 ticks (2 s each) between the reboot announcement and the reboot, allowing the announcement to downlink
static constexpr FwSizeType REBOOT_DELAY_TICKS = 1;

// Instantiate a malloc allocator for the sequencer buffer allocation
Fw::MallocAllocator mallocator;

// The topology divides the incoming clock signal (1Hz) into sub-signals: 1Hz, 1/2Hz, and 1/4Hz and
// zero offset for all the dividers
Svc::RateGroupDriver::DividerSet rateGroupDivisorsSet{{{1, 0}, {2, 0}, {4, 0}}};

// Rate group contexts are unused in this project
Svc::ActiveRateGroup::ContextArray rateGroup1Context(0);
Svc::ActiveRateGroup::ContextArray rateGroup2Context(0);
Svc::ActiveRateGroup::ContextArray rateGroup3Context(0);

enum TopologyConstants {
    COMM_PRIORITY = 34,
};

/**
 * \brief configure/setup components in project-specific way
 */
void configureTopology() {
    // Rate group driver needs a divisor list
    rateGroupDriverComp.configure(rateGroupDivisorsSet);

    // Rate groups require context arrays
    rateGroup1Comp.configure(rateGroup1Context);
    rateGroup2Comp.configure(rateGroup2Context);
    rateGroup3Comp.configure(rateGroup3Context);

    // Fault response sequencer needs memory to hold the contents of command sequences
    fpSeq.allocateBuffer(0, mallocator, SEQUENCER_BUFFER_SIZE);

    // Fault protection: where response sequences are read from, how long a reboot waits for its announcement to
    // downlink, and how long a FATAL waits for the fault response before falling back to abort
    Svc::FaultProtection::sequenceResponder.configure(Fw::FileNameString(FAULT_SEQUENCE_DIRECTORY));
    Svc::FaultProtection::rebootResponder.configure(REBOOT_DELAY_TICKS);
    CdhCore::fatalHandler.configure(FATAL_FALLBACK_DELAY);

    // Restrict file access to the working directory (where PrmDb.dat lives)
    FileHandling::fileUplink.configure(".");
    FileHandling::fileDownlink.configure(".");
    FileHandling::prmDb.configureSandbox(".");
}

// Public functions for use in main program are namespaced with deployment name FaultReference
namespace FaultReference {
void setupTopology(const TopologyState& state) {
    // Autocoded initialization. Function provided by autocoder.
    initComponents(state);
    // Autocoded id setup. Function provided by autocoder.
    setBaseIds();
    // Autocoded connection wiring. Function provided by autocoder.
    connectComponents();
    // Autocoded configuration. Function provided by autocoder.
    configComponents(state);
    if (state.hostname != nullptr && state.port != 0) {
        comDriver.configure(state.hostname, state.port);
    }
    // Project-specific component configuration. Function provided above.
    configureTopology();
    // Autocoded command registration. Function provided by autocoder.
    regCommands();
    // Autocoded parameter file read (prmDb). Function provided by autocoder.
    readParameters();
    // Autocoded parameter loading. Function provided by autocoder.
    loadParameters();
    // Autocoded task kick-off (active components). Function provided by autocoder.
    startTasks(state);
    // Initialize socket client communication if and only if there is a valid specification
    if (state.hostname != nullptr && state.port != 0) {
        Os::TaskString name("ReceiveTask");
        comDriver.start(name, COMM_PRIORITY, Default::STACK_SIZE);
    }
}

void startRateGroups(const Fw::TimeInterval& interval) {
    // This timer drives the fundamental tick rate of the system; blocks until stopRateGroups() is called
    linuxTimer.startTimer(interval);
}

void stopRateGroups() {
    linuxTimer.quit();
}

void teardownTopology(const TopologyState& state) {
    // Autocoded (active component) task clean-up. Functions provided by topology autocoder.
    stopTasks(state);
    freeThreads(state);

    // Stop the comDriver component, free thread
    comDriver.stop();
    (void)comDriver.join();

    // Resource deallocation
    fpSeq.deallocateBuffer(mallocator);

    tearDownComponents(state);
    deinitComponents(state);
}
}  // namespace FaultReference
