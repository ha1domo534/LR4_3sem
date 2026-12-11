#include "banker.h"
#include "maternity.h"
#include "race.h"

#include <gtest/gtest.h>

#include <sstream>

using namespace lr4;

TEST(RaceTest, EveryPrimitiveKeepsAllCharacters) {
    for (Primitive p : allPrimitives()) {
        RaceResult r = runRace(p, 4, 2000, 7);
        EXPECT_TRUE(r.consistent) << primitiveName(p);
        EXPECT_EQ(r.track.size(), 8000U);
        for (char c : r.track) {
            ASSERT_GE(c, 33);
            ASSERT_LE(c, 126);
        }
    }
}

TEST(RaceTest, MonitorAlternatesStrictly) {
    RaceResult r = runRace(Primitive::Monitor, 3, 50, 1);
    for (std::size_t i = 0; i < r.owners.size(); i++) EXPECT_EQ(r.owners[i], static_cast<int>(i % 3));
}

TEST(RaceTest, BarrierWritesRoundsInThreadOrder) {
    RaceResult r = runRace(Primitive::Barrier, 4, 10, 1);
    for (std::size_t i = 0; i < r.owners.size(); i++) EXPECT_EQ(r.owners[i], static_cast<int>(i % 4));
}

TEST(RaceTest, PrimitiveNamesRoundTrip) {
    for (Primitive p : allPrimitives()) {
        Primitive q{};
        ASSERT_TRUE(parsePrimitive(primitiveName(p), q));
        EXPECT_EQ(p, q);
    }
    Primitive q{};
    EXPECT_FALSE(parsePrimitive("rwlock", q));
}

TEST(DateTest, ParseValidateAndCompare) {
    EXPECT_TRUE(Date::parse("29.02.2024").has_value());
    EXPECT_FALSE(Date::parse("29.02.2023").has_value());
    EXPECT_FALSE(Date::parse("32.12.2020").has_value());
    EXPECT_FALSE(Date::parse("1.1.2020").has_value());
    EXPECT_EQ((Date{1, 1, 1970}).toDays(), 0);
    EXPECT_EQ((Date{1, 3, 2024}).toDays() - (Date{28, 2, 2024}).toDays(), 2);
    EXPECT_EQ(fullYears({15, 6, 1990}, {14, 6, 2020}), 29);
    EXPECT_EQ(fullYears({15, 6, 1990}, {15, 6, 2020}), 30);
}

TEST(MaternityTest, ParallelEqualsSequentialForAnyThreadCount) {
    auto data = generateRecords(100'003, 5);
    const Date from{1, 1, 2018}, to{31, 12, 2021};
    AgeStatistics seq = averageAgeSequential(data, from, to);
    EXPECT_GT(seq.count, 0);
    for (int t : {1, 2, 3, 7, 16}) {
        AgeStatistics par = averageAgeParallel(data, from, to, t);
        EXPECT_EQ(par.count, seq.count) << t;
        EXPECT_EQ(par.ageSum, seq.ageSum) << t;
    }
}

TEST(MaternityTest, KnownRecords) {
    std::vector<MaternityRecord> data = {
        {"А", {10, 5, 1990}, {9, 5, 2020}},    // 29 лет, в периоде
        {"Б", {1, 1, 2000}, {1, 1, 2021}},     // 21 год, в периоде
        {"В", {1, 1, 1980}, {1, 1, 2019}},     // вне периода
    };
    AgeStatistics s = averageAgeSequential(data, {1, 1, 2020}, {31, 12, 2021});
    EXPECT_EQ(s.count, 2);
    EXPECT_DOUBLE_EQ(s.average(), 25.0);
}

namespace {
Banker classic() {
    std::istringstream in("5 3  3 3 2  7 5 3  3 2 2  9 0 2  2 2 2  4 3 3  0 1 0  2 0 0  3 0 2  2 1 1  0 0 2");
    return Banker::fromStream(in);
}
}  // namespace

TEST(BankerTest, ClassicExampleIsSafe) {
    Banker b = classic();
    auto seq = b.safeSequence();
    ASSERT_TRUE(seq.has_value());
    EXPECT_EQ(*seq, (std::vector<int>{1, 3, 0, 2, 4}));
}

TEST(BankerTest, RequestsGrantedDeniedOrUnsafe) {
    Banker b = classic();
    EXPECT_EQ(b.request(1, {1, 0, 2}), RequestResult::Granted);
    EXPECT_EQ(b.available(), (Vec{2, 3, 0}));
    EXPECT_EQ(b.request(4, {3, 3, 0}), RequestResult::NotAvailable);
    EXPECT_EQ(b.request(0, {0, 2, 0}), RequestResult::Unsafe);
    EXPECT_EQ(b.available(), (Vec{2, 3, 0}));   // отказ не меняет состояние
    EXPECT_EQ(b.request(2, {7, 0, 0}), RequestResult::ExceedsNeed);
}

TEST(BankerTest, SimulationFinishesAndReturnsEverything) {
    for (unsigned seed = 1; seed <= 5; seed++) {
        BankerSimulation sim(classic());
        auto events = sim.run(seed);
        EXPECT_FALSE(events.empty());
        EXPECT_EQ(sim.banker().available(), (Vec{10, 5, 7}));
    }
}

TEST(BankerTest, RejectsInvalidInput) {
    std::istringstream bad("2 2  1 1  1 1  1 1  2 0  0 0");   // allocation больше max
    EXPECT_THROW(Banker::fromStream(bad), std::invalid_argument);
    std::istringstream cut("2 2  1 1  1 1");
    EXPECT_THROW(Banker::fromStream(cut), std::invalid_argument);
}
