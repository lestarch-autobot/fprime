// ======================================================================
// \title  ComponentStoreTesterTestMain.cpp
// \brief  Unit tests of the ComponentStoreTester test component
// ======================================================================

#include "ComponentStoreTesterTester.hpp"

TEST(ComponentStoreTester, Started) {
    Ref::ComponentStoreTesterTester tester;
    tester.testStarted();
}

TEST(ComponentStoreTester, Pattern) {
    Ref::ComponentStoreTesterTester tester;
    tester.testPattern();
}

TEST(ComponentStoreTester, Store) {
    Ref::ComponentStoreTesterTester tester;
    tester.testStore();
}

TEST(ComponentStoreTester, Load) {
    Ref::ComponentStoreTesterTester tester;
    tester.testLoad();
}

TEST(ComponentStoreTester, StoreStoreLoad) {
    Ref::ComponentStoreTesterTester tester;
    tester.testStoreStoreLoad();
}

TEST(ComponentStoreTester, StoreAlternate) {
    Ref::ComponentStoreTesterTester tester;
    tester.testStoreAlternate();
}

TEST(ComponentStoreTester, StoreAlternateFailure) {
    Ref::ComponentStoreTesterTester tester;
    tester.testStoreAlternateFailure();
}

TEST(ComponentStoreTester, LoadEither) {
    Ref::ComponentStoreTesterTester tester;
    tester.testLoadEither();
}

TEST(ComponentStoreTester, Unexpected) {
    Ref::ComponentStoreTesterTester tester;
    tester.testUnexpected();
}

TEST(ComponentStoreTester, Refused) {
    Ref::ComponentStoreTesterTester tester;
    tester.testRefused();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
