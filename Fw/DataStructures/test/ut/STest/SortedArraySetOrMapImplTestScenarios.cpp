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

namespace {

//! Run a random scenario over an array of rules
template <U32 N>
void runRandom(const char* scenarioName,                   //!< The name of the random scenario
               const Fw::StringBase& boundedScenarioName,  //!< The name of the bounded scenario
               Rule* (&rules)[N],                          //!< The rules
               State& state,                               //!< The state
               U32 maxNumSteps                             //!< The maximum number of steps
) {
    STest::RandomScenario<State> scenario(scenarioName, rules, N);
    STest::BoundedScenario<State> boundedScenario(boundedScenarioName.toChar(), scenario, maxNumSteps);
    const U32 numSteps = boundedScenario.run(state);
    printf("Ran %u steps.\n", numSteps);
}

}  // namespace

void random(const Fw::StringBase& name, State& state, U32 maxNumSteps) {
    Rule* rules[] = {&Rules::clear,      &Rules::find,          &Rules::findExisting, &Rules::insertExisting,
                     &Rules::insertFull, &Rules::insertNotFull, &Rules::remove,       &Rules::removeExisting};
    runRandom("RandomScenario", name, rules, state, maxNumSteps);
}

void randomDense(const Fw::StringBase& name, State& state, U32 maxNumSteps) {
    // Start from a full container holding the even keys below
    // State::smallKeyRange, so that the rules act on a large container
    state.impl.clear();
    state.modelMap.clear();
    for (FwSizeType i = 0; i < State::capacity; i++) {
        const auto key = static_cast<State::KeyType>(2 * i);
        const auto value = static_cast<State::ValueType>(i);
        ASSERT_EQ(state.impl.insert(key, value), Success::SUCCESS);
        state.modelMap[key] = value;
    }
    // Pick keys from the small key range, so that a picked key is stored
    // about half the time
    const bool useSmallKeys = state.useSmallKeys;
    state.useSmallKeys = true;
    // Omit the clear and remove-existing rules, so that the container does
    // not shrink quickly. The remove rule still removes the stored keys that
    // it picks.
    Rule* rules[] = {&Rules::find,       &Rules::findExisting,  &Rules::insertExisting,
                     &Rules::insertFull, &Rules::insertNotFull, &Rules::remove};
    runRandom("RandomDenseScenario", name, rules, state, maxNumSteps);
    state.useSmallKeys = useSmallKeys;
}

}  // namespace Scenarios

}  // namespace SortedArraySetOrMapImplTest

}  // namespace Fw
