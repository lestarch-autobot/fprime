// ======================================================================
// \title  SortedArraySetOrMapImplTestScenarios.cpp
// \author lestarch-autobot
// \brief  SortedArraySetOrMapImpl test scenarios
// ======================================================================

#include "Fw/DataStructures/test/ut/STest/SortedArraySetOrMapImplTestScenarios.hpp"
#include "Fw/DataStructures/test/ut/STest/SortedArraySetOrMapImplTestRules.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Fw {

namespace SortedArraySetOrMapImplTest {

namespace Scenarios {

void random(const Fw::StringBase& name, State& state, U32 maxNumSteps) {
    Rule* rules[] = {&Rules::clear,      &Rules::find,          &Rules::findExisting, &Rules::insertExisting,
                     &Rules::insertFull, &Rules::insertNotFull, &Rules::remove,       &Rules::removeExisting};
    STest::RandomScenario<State> scenario("RandomScenario", rules,
                                          sizeof(rules) / sizeof(STest::RandomScenario<State>*));
    STest::BoundedScenario<State> boundedScenario(name.toChar(), scenario, maxNumSteps);
    const U32 numSteps = boundedScenario.run(state);
    printf("Ran %u steps.\n", numSteps);
}

void randomDense(const Fw::StringBase& name, State& state, U32 maxNumSteps) {
    // Pick keys from a small range, so that a picked key is often stored
    state.useSmallKeys = true;
    // Omit the clear and remove-existing rules, so that the container does
    // not shrink quickly. The remove rule still removes the stored keys that
    // it picks.
    Rule* rules[] = {&Rules::find,       &Rules::findExisting,  &Rules::insertExisting,
                     &Rules::insertFull, &Rules::insertNotFull, &Rules::remove};
    STest::RandomScenario<State> scenario("RandomDenseScenario", rules,
                                          sizeof(rules) / sizeof(STest::RandomScenario<State>*));
    STest::BoundedScenario<State> boundedScenario(name.toChar(), scenario, maxNumSteps);
    const U32 numSteps = boundedScenario.run(state);
    printf("Ran %u steps.\n", numSteps);
}

}  // namespace Scenarios

}  // namespace SortedArraySetOrMapImplTest

}  // namespace Fw
