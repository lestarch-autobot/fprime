// ======================================================================
// \title  SortedArraySetOrMapImplTestScenarios.hpp
// \author lestarch-autobot
// \brief  SortedArraySetOrMapImpl test scenarios
// ======================================================================

#ifndef SortedArraySetOrMapImplTestScenarios_HPP
#define SortedArraySetOrMapImplTestScenarios_HPP

#include "Fw/DataStructures/test/ut/STest/SortedArraySetOrMapImplTestState.hpp"

namespace Fw {

namespace SortedArraySetOrMapImplTest {

namespace Scenarios {

//! Run the random scenario with every rule
void random(const Fw::StringBase& name, State& state, U32 maxNumSteps);

//! Run the random scenario with keys picked from a small range and
//! without the clear and remove-existing rules. The size of the container
//! at the start is the caller's choice.
void randomDense(const Fw::StringBase& name, State& state, U32 maxNumSteps);

}  // namespace Scenarios

}  // namespace SortedArraySetOrMapImplTest

}  // namespace Fw

#endif
