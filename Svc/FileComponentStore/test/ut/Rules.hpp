// ======================================================================
// \title  Rules.hpp
// \brief  Rules and model store of the RandomRules test of FileComponentStore
// ======================================================================

#ifndef Svc_FileComponentStore_Rules_HPP
#define Svc_FileComponentStore_Rules_HPP

#include <memory>
#include <set>

#include "STest/Rule/Rule.hpp"
#include "Svc/FileComponentStore/test/ut/FileComponentStoreTester.hpp"

namespace Svc {
namespace FileComponentStoreRules {

using Tester = FileComponentStoreTester;

//! A stored value
struct Value {
    U32 tag = 0;
    Tester::Bytes data;
};

//! What the model store knows of one record
struct Slot {
    bool onStorage = false;  //!< Whether a value is on storage
    Value stored;            //!< That value
    bool uncertain = false;  //!< Whether an interrupted store may have replaced it with `interrupted`
    Value interrupted;       //!< The value of the interrupted store
    bool held = false;       //!< Whether a store is held (ON_SCHEDULE mode)
    Value heldValue;         //!< The held value
    U32 heldRequest = 0;     //!< Request identifier (buffer context) of the held store
};

//! The component under test with its model store
class State {
  public:
    State();

    //! Start a new component instance on the same directory, as a software restart does
    void restart();

    //! Check the store completions received since the last call against the expected ones, in order
    void expectStoreDone(const std::vector<std::pair<U32, ComponentStoreStatus>>& expected);

    //! Load a record and check the answer against the model; settles an uncertain record
    void checkLoad(U16 client, U16 record);

    //! Number of held stores
    U32 numHeld() const;

    //! Check what holds after every rule
    void checkInvariants();

    TestEnvironment env;
    std::unique_ptr<Tester> tester;
    FileComponentStore_WriteMode mode = FileComponentStore_WriteMode::ON_REQUEST;
    Slot slots[Tester::NUM_CLIENTS][Tester::NUM_RECORDS];
    U32 requests = 0;     //!< Number of store and load requests sent
    U32 completions = 0;  //!< Number of completions received
    U32 lost = 0;         //!< Number of held stores lost at a restart
};

//! Apply numSteps randomly chosen rules to a fresh state
void run(U32 numSteps);

}  // namespace FileComponentStoreRules
}  // namespace Svc

#endif
