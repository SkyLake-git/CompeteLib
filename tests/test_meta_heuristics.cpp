#include <gtest/gtest.h>

#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "meta_heuristics.hpp"

namespace {
    struct AddState : abstract_sequential_state<int> {
        int sum = 0;
        int steps = 0;
        int max_steps = 3;
        std::vector<int> choices = {1, 5, 3, 2};
        bool use_hash = false;
        int reject_op = -999;
        std::vector<int> history;

        bool next(const int &op) override {
            if (op == reject_op) return false;
            sum += op;
            ++steps;
            history.push_back(op);
            return true;
        }

        void expand(emitter emit) const override {
            if (steps >= max_steps) return;
            for (int op: choices) {
                emit(op);
            }
        }

        long long calculate_next_score(const int &op) const override {
            return static_cast<long long>(sum + op);
        }

        bool is_terminal() const override {
            return steps >= max_steps;
        }

        std::optional<unsigned long long> next_hash(const int &op) const override {
            if (!use_hash) return std::nullopt;
            return static_cast<unsigned long long>(sum + op + 10000);
        }
    };

    struct NotAState {
        using operation_type = int;
    };

    struct MissingExpandState : abstract_sequential_state<int> {
        bool next(const int &) override { return true; }
        long long calculate_next_score(const int &) const override { return 0; }
    };

    struct StructOp {
        int delta{};
        int tag{};
    };

    struct StructOpState : abstract_sequential_state<StructOp> {
        int sum = 0;
        int last_tag = -1;
        bool use_hash = false;
        std::vector<StructOp> choices;

        bool next(const StructOp &op) override {
            if (op.delta < 0) return false;
            sum += op.delta;
            last_tag = op.tag;
            return true;
        }

        void expand(emitter emit) const override {
            for (const auto &op: choices) {
                emit({op.delta, op.tag});
            }
        }

        long long calculate_next_score(const StructOp &op) const override {
            return static_cast<long long>(sum + std::abs(op.delta));
        }

        std::optional<unsigned long long> next_hash(const StructOp &op) const override {
            if (!use_hash) return std::nullopt;
            return static_cast<unsigned long long>(sum + op.delta + 10000);
        }
    };

    TEST(MetaHeuristicsTest, SequentialStateConcept) {
        static_assert(SequentialState<AddState>);
        static_assert(SequentialState<StructOpState>);
        static_assert(!SequentialState<NotAState>);
        static_assert(!SequentialState<MissingExpandState>);
        static_assert(!SequentialState<int>);
        SUCCEED();
    }

    TEST(MetaHeuristicsTest, SimulatedAnnealingBasicAndAnalytics) {
        simulated_annealing<long long> sa(100.0, 1.0, 5000);
        EXPECT_DOUBLE_EQ(sa.temperature, 100.0);
        EXPECT_DOUBLE_EQ(sa.target_temperature, 1.0);
        EXPECT_EQ(sa.time_limit, 5000);
        EXPECT_TRUE(sa.analytics_enabled);
        EXPECT_FALSE(sa.timeout());

        // Strictly improving transitions are always accepted
        for (int i = 0; i < 20; ++i) {
            EXPECT_TRUE(sa.should_accept(100, 101));
            EXPECT_TRUE(sa.should_accept(100, 150, {.label = 1}));
        }

        // Equal score (diff == 0): exp(0) == 1.0 >= randf() -> accepted almost always
        int accepted_zero = 0;
        for (int i = 0; i < 50; ++i) {
            if (sa.should_accept(100, 100, {.label = 1})) {
                ++accepted_zero;
            }
        }
        EXPECT_GT(accepted_zero, 45);

        // Huge negative diff: exp(-1e9 / T) == 0 -> always rejected
        for (int i = 0; i < 20; ++i) {
            EXPECT_FALSE(sa.should_accept(1'000'000'000LL, 0LL, {.label = 2}));
        }

        EXPECT_EQ(sa.sa_analytics[1].iterations, 50);
        EXPECT_EQ(sa.sa_analytics[2].iterations, 20);
        EXPECT_EQ(sa.sa_analytics[2].rejected, 20);
        EXPECT_EQ(sa.sa_analytics[2].accepted, 0);

        // print_analytics when enabled
        {
            std::ostringstream captured;
            auto *old_buf = std::cerr.rdbuf(captured.rdbuf());
            sa.print_analytics();
            std::cerr.rdbuf(old_buf);
            const std::string out = captured.str();
            EXPECT_NE(out.find("-- simulated_annealing: analytics --"), std::string::npos);
            EXPECT_NE(out.find("iterations   : 70"), std::string::npos);
        }

        // print_analytics when disabled
        {
            sa.analytics_enabled = false;
            std::ostringstream captured;
            auto *old_buf = std::cerr.rdbuf(captured.rdbuf());
            sa.print_analytics();
            std::cerr.rdbuf(old_buf);
            EXPECT_NE(captured.str().find("analytics disabled"), std::string::npos);
        }

        // Immediate timeout check
        simulated_annealing<int> sa_zero(10.0, 1.0, 0);
        EXPECT_TRUE(sa_zero.timeout());
    }

    TEST(MetaHeuristicsTest, BeamSearchOptimizationAndTerminals) {
        AddState origin;
        origin.max_steps = 3;
        origin.choices = {1, 5, 3, 2};

        beam_search<AddState> bs(origin, 2);
        EXPECT_TRUE(bs.analytics_enabled);
        EXPECT_EQ(bs.beam.size(), 1u);

        // Step 1: top-2 from {1, 5, 3, 2} are 5 and 3
        EXPECT_TRUE(bs.step());
        ASSERT_EQ(bs.beam.size(), 2u);
        EXPECT_EQ(bs.beam[0].sum, 5);
        EXPECT_EQ(bs.beam[1].sum, 3);
        EXPECT_FALSE(bs.beam[0].is_terminal());

        // Step 2: top-2 from {6,10,8,7} U {4,8,6,5} are 10 (5+5) and 8 (5+3, earlier order than 3+5)
        auto [best2, advanced2] = bs.next();
        EXPECT_TRUE(advanced2);
        EXPECT_EQ(best2.sum, 10);
        ASSERT_EQ(bs.beam.size(), 2u);
        EXPECT_EQ(bs.beam[0].sum, 10);
        EXPECT_EQ(bs.beam[1].sum, 8);
        EXPECT_EQ(bs.beam[1].history, (std::vector<int>{5, 3})); // earlier order tie-break

        // Step 3: states reach steps == max_steps (terminal) and remain accessible in beam
        auto [best3, advanced3] = bs.next();
        EXPECT_TRUE(advanced3);
        EXPECT_TRUE(best3.is_terminal());
        EXPECT_EQ(best3.sum, 15);
        ASSERT_EQ(bs.beam.size(), 2u);
        EXPECT_TRUE(bs.beam[0].is_terminal());
        EXPECT_TRUE(bs.beam[1].is_terminal());

        // Step 4: all states in beam are terminal, so step stops without expanding further
        EXPECT_FALSE(bs.step());
        EXPECT_EQ(bs.beam[0].sum, 15);
        EXPECT_EQ(bs.bs_analytics.iterations, 3);
        EXPECT_GT(bs.bs_analytics.accepted, 0);
    }

    TEST(MetaHeuristicsTest, BeamSearchDeduplicationAndRejection) {
        AddState origin;
        origin.max_steps = 2;
        origin.choices = {10, 5, 5, 3}; // 10 is rejected, duplicate 5 has same hash
        origin.reject_op = 10;
        origin.use_hash = true;

        beam_search<AddState> bs(origin, 3);
        EXPECT_TRUE(bs.step());

        // 10 rejected, second 5 deduplicated -> only {5, 3} survive
        ASSERT_EQ(bs.beam.size(), 2u);
        EXPECT_EQ(bs.beam[0].sum, 5);
        EXPECT_EQ(bs.beam[1].sum, 3);
    }

    TEST(MetaHeuristicsTest, BeamSearchEmptyExpansionStops) {
        AddState origin;
        origin.max_steps = 0; // expand() yields nothing
        beam_search<AddState> bs(origin, 4);
        EXPECT_FALSE(bs.step());
        auto [best, advanced] = bs.next();
        EXPECT_FALSE(advanced);
        EXPECT_EQ(best.sum, 0);
    }

    TEST(MetaHeuristicsTest, BeamSearchFallbackHeapAndLargeSeen) {
        // Force fallback from nth_element (first_k = 2 * beam_width = 4) into make_heap
        // by having top candidates rejected or deduplicated, while checking exact tie-break order.
        StructOpState origin;
        origin.use_hash = true;
        origin.choices = {
            {-100, 0}, // rejected (score 100)
            {-90, 1}, // rejected (score 90)
            {50, 2}, // accepted #1 (score 50, tag 2)
            {50, 3}, // duplicate hash of 50
            {50, 4}, // duplicate hash of 50
            {-80, 5}, // rejected (score 80)
            {30, 6}, // accepted #2 (score 30, tag 6, earlier order than tag 7)
            {30, 7}, // duplicate hash of 30
            {10, 8},
        };
        beam_search<StructOpState> bs(origin, 2);
        EXPECT_TRUE(bs.step());
        ASSERT_EQ(bs.beam.size(), 2u);
        EXPECT_EQ(bs.beam[0].sum, 50);
        EXPECT_EQ(bs.beam[0].last_tag, 2);
        EXPECT_EQ(bs.beam[1].sum, 30);
        EXPECT_EQ(bs.beam[1].last_tag, 6);

        // Spill flat seen_vec_ (> 64) into unordered_set seen_set_
        StructOpState large_origin;
        large_origin.use_hash = true;
        for (int i = 0; i < 100; ++i) {
            large_origin.choices.push_back({i, i});
            large_origin.choices.push_back({i, i + 1000}); // duplicate hash
        }
        beam_search<StructOpState> large_bs(large_origin, 80);
        EXPECT_TRUE(large_bs.step());
        ASSERT_EQ(large_bs.beam.size(), 80u);
        EXPECT_EQ(large_bs.beam[0].sum, 99);
        EXPECT_EQ(large_bs.beam[0].last_tag, 99);
        EXPECT_EQ(large_bs.beam[79].sum, 20);
        EXPECT_EQ(large_bs.beam[79].last_tag, 20);
    }

    TEST(MetaHeuristicsTest, BeamSearchZeroWidthReturnsFalse) {
        AddState origin;
        beam_search<AddState> bs(origin, 0);
        EXPECT_FALSE(bs.step());
        EXPECT_EQ(bs.beam.size(), 1u);
    }
} // namespace
