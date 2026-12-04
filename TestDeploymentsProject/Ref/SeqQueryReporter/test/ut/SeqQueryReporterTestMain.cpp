// ======================================================================
// \title  SeqQueryReporterTestMain.cpp
// \brief  Unit tests of the SeqQueryReporter test component
// ======================================================================

#include <limits>

#include "SeqQueryReporterTester.hpp"

// Fewer positions asked for than rows are upcoming: only those asked for are reported
TEST(Query, CountBelowUpcoming) {
    Ref::SeqQueryReporterTester tester;
    tester.query(3, 16);
    tester.query(1, 2);
}

// As many positions asked for as rows are upcoming: all reported, and no query past the last
TEST(Query, CountEqualsUpcoming) {
    Ref::SeqQueryReporterTester tester;
    tester.query(5, 5);
}

// More positions asked for than rows are upcoming: the total gives the rows found, and the first invalid reply ends
// the queries, however large the count
TEST(Query, CountAboveUpcoming) {
    Ref::SeqQueryReporterTester tester;
    tester.query(16, 4);
    tester.query(std::numeric_limits<FwSizeType>::max(), 3);
}

// No row upcoming: one query, no row reported, total 0
TEST(Query, NoneUpcoming) {
    Ref::SeqQueryReporterTester tester;
    tester.query(2, 0);
}

// Count 0: no query, total 0
TEST(Query, CountZero) {
    Ref::SeqQueryReporterTester tester;
    tester.query(0, 4);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
