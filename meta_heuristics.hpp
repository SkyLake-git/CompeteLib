#pragma once
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

#include "debug.hpp"
#include "typings.hpp"
#include "utils.hpp"

template<class Operation>
struct abstract_sequential_state {
    using operation_type = Operation;

    struct emitter {
        void *ctx{};
        void (*fn)(void *, Operation){};

        template<class F>
            requires (!std::same_as<std::remove_cvref_t<F>, emitter>) &&
                     std::invocable<F&, Operation>
        emitter(F &&callback) noexcept
            : ctx(const_cast<void *>(static_cast<const void *>(std::addressof(callback)))),
              fn([](void *p, Operation operation) {
                  (*static_cast<std::remove_reference_t<F> *>(p))(std::move(operation));
              }) {
        }

        void operator()(Operation operation) const {
            fn(ctx, std::move(operation));
        }
    };

    virtual ~abstract_sequential_state() = default;
    virtual bool next(const Operation &) = 0;
    virtual void expand(emitter emit) const = 0;
    virtual long long calculate_next_score(const Operation &) const = 0;
    // 解が完成しているか
    virtual bool is_terminal() const { return false; }
    virtual std::optional<unsigned long long> next_hash(const Operation &) const { return std::nullopt; }
};

template<Arithmetic T>
struct simulated_annealing {
    struct analytics {
        int iterations{};
        int accepted{};
        int rejected{};
        T score_balance{};
    };

    struct neighbor_data {
        int label{};
    };

    double temperature;
    double target_temperature;
    long long time_limit;
    stopwatch sa_stopwatch{};
    std::unordered_map<int, analytics> sa_analytics;
    bool analytics_enabled;


    explicit simulated_annealing(double initial_temperature, double target_temperature, long long time_limit) {
        temperature = initial_temperature;
        this->target_temperature = target_temperature;
        this->time_limit = time_limit;
        this->analytics_enabled = !IS_ONLINE_JUDGE;
    }

    bool timeout() const {
        return sa_stopwatch.elapsed_ms() >= time_limit;
    }

    bool should_accept(T score, T new_score, const neighbor_data &data) {
        double slope = static_cast<double>(sa_stopwatch.elapsed_ms()) / time_limit;

        double current_temperature = temperature + (target_temperature - temperature) * slope;

        T diff = new_score - score;
        if (diff > 0) {
            return true;
        }

        bool res = exp(static_cast<double>(diff) / current_temperature) > randf();

        if (analytics_enabled) {
            ++sa_analytics[data.label].iterations;
            if (res) {
                sa_analytics[data.label].score_balance += diff;
                ++sa_analytics[data.label].accepted;
                return true;
            }
            ++sa_analytics[data.label].rejected;
            return false;
        }

        return res;
    }

    bool should_accept(T score, T new_score) {
        return should_accept(score, new_score, neighbor_data{-1});
    }

    void print_analytics() const {
        if (!analytics_enabled) {
            std::cerr << "simulated_annealing: analytics disabled" << "\n";
            return;
        }
        analytics aggregated_analytics;

        std::string iterations_breakdown;
        for (const analytics &label_analytics: sa_analytics | std::views::values) {
            aggregated_analytics.iterations += label_analytics.iterations;
            aggregated_analytics.accepted += label_analytics.accepted;
            aggregated_analytics.rejected += label_analytics.rejected;
            aggregated_analytics.score_balance += label_analytics.score_balance;
        }

        for (auto &[label, label_analytics]: sa_analytics) {
            iterations_breakdown += format_patched(
                "- {:<4}: iterations {:>5} ({:>5}/{:<5}), accepted {:>5} ({:>5}/{:<5}), rejected {:>5} ({:>5}/{:<5}), score balance: {}\n",
                label,
                format_patched("{:.1f}%", static_cast<double>(label_analytics.iterations) / aggregated_analytics.iterations * 100),
                label_analytics.iterations,
                aggregated_analytics.iterations,
                format_patched("{:.1f}%", static_cast<double>(label_analytics.accepted) / aggregated_analytics.accepted * 100),
                label_analytics.accepted,
                aggregated_analytics.accepted,
                format_patched("{:.1f}%", static_cast<double>(label_analytics.rejected) / aggregated_analytics.rejected * 100),
                label_analytics.rejected,
                aggregated_analytics.rejected,
                label_analytics.score_balance
            );
        }


        std::cerr << "-- simulated_annealing: analytics --" << "\n";
        std::cerr << "iterations   : " << aggregated_analytics.iterations << "\n";
        std::cerr << "accepted     : " << aggregated_analytics.accepted << "\n";
        std::cerr << "rejected     : " << aggregated_analytics.rejected << "\n";
        std::cerr << "score balance: " << aggregated_analytics.score_balance << "\n";
        std::cerr << iterations_breakdown << "\n";
    }
};

template<class T>
concept SequentialState =
        requires
        {
            typename T::operation_type;
        } &&
        std::derived_from<T, abstract_sequential_state<typename T::operation_type>> &&
        (!std::is_abstract_v<T>);

template<SequentialState T>
struct beam_search {
    struct analytics {
        int iterations;
        int accepted;
        int discarded;
        int total_neighbors;
    };

    using operation_type = T::operation_type;

protected:
    static constexpr std::size_t flat_seen_threshold = 64;

    struct candidate {
        long long score{};
        std::uint32_t order{};
        std::uint32_t state_index{};
        operation_type operation;
    };

    std::vector<candidate> next_beam_{};
    std::vector<T> composited_beam_{};
    std::vector<unsigned long long> seen_vec_{};
    std::unordered_set<unsigned long long> seen_set_{};

    bool insert_seen(unsigned long long h) {
        if (!seen_set_.empty()) {
            return seen_set_.insert(h).second;
        }
        for (const unsigned long long v: seen_vec_) {
            if (v == h) {
                return false;
            }
        }
        if (seen_vec_.size() < flat_seen_threshold) {
            seen_vec_.push_back(h);
            return true;
        }
        seen_set_.reserve(seen_vec_.size() * 2);
        seen_set_.insert(seen_vec_.begin(), seen_vec_.end());
        seen_vec_.clear();
        return seen_set_.insert(h).second;
    }

public:
    int beam_width{};
    std::vector<T> beam{};
    analytics bs_analytics{};
    bool analytics_enabled{};

    explicit beam_search(T origin_state, int beam_width) : beam_width(beam_width) {
        if (beam_width > 0) {
            const auto bw = static_cast<std::size_t>(beam_width);
            beam.reserve(bw);
            composited_beam_.reserve(bw);
            if (bw <= flat_seen_threshold) {
                seen_vec_.reserve(bw);
            }
        }
        beam.push_back(std::move(origin_state));
        analytics_enabled = !IS_ONLINE_JUDGE;
    }

    bool step() {
        next_beam_.clear();
        std::uint32_t order = 0;
        for (std::size_t idx = 0; idx < beam.size(); ++idx) {
            const T &cur = beam[idx];
            if (cur.T::is_terminal()) {
                continue;
            }
            const auto state_index = static_cast<std::uint32_t>(idx);
            auto emit = [&](operation_type next_op) {
                const long long score = cur.T::calculate_next_score(next_op);
                next_beam_.emplace_back(score, order++, state_index, std::move(next_op));
            };
            cur.T::expand(emit);
        }
        if (next_beam_.empty()) {
            return false;
        }

        const std::size_t total_candidates = next_beam_.size();
        const std::size_t target_width = beam_width > 0 ? static_cast<std::size_t>(beam_width) : 0;

        composited_beam_.clear();
        seen_vec_.clear();
        if (!seen_set_.empty()) {
            seen_set_.clear();
        }

        if (target_width > 0) {
            auto candidate_better = [](const candidate &a, const candidate &b) {
                if (a.score != b.score) {
                    return a.score > b.score;
                }
                return a.order < b.order;
            };
            auto candidate_worse = [](const candidate &a, const candidate &b) {
                if (a.score != b.score) {
                    return a.score < b.score;
                }
                return a.order > b.order;
            };

            auto accept = [&](const candidate &c) {
                if (const std::optional<unsigned long long> hash = beam[c.state_index].T::next_hash(c.operation);
                    hash.has_value() && !insert_seen(*hash)) {
                    return;
                }
                T new_state = beam[c.state_index];
                if (!new_state.T::next(c.operation)) {
                    return;
                }
                if (analytics_enabled) {
                    ++bs_analytics.accepted;
                }
                composited_beam_.push_back(std::move(new_state));
            };

            const std::size_t first_k =
                    (next_beam_.size() / 2 > target_width) ? target_width * 2 : next_beam_.size();
            auto mid = next_beam_.begin() + static_cast<std::ptrdiff_t>(first_k);
            if (mid < next_beam_.end()) {
                std::nth_element(next_beam_.begin(), mid, next_beam_.end(), candidate_better);
            }
            std::sort(next_beam_.begin(), mid, candidate_better);

            for (auto it = next_beam_.begin(); it != mid && composited_beam_.size() < target_width; ++it) {
                accept(*it);
            }

            if (composited_beam_.size() < target_width && mid < next_beam_.end()) {
                std::make_heap(mid, next_beam_.end(), candidate_worse);
                auto heap_end = next_beam_.end();
                while (mid < heap_end && composited_beam_.size() < target_width) {
                    std::pop_heap(mid, heap_end, candidate_worse);
                    --heap_end;
                    accept(*heap_end);
                }
            }
        }

        next_beam_.clear();

        if (analytics_enabled) {
            ++bs_analytics.iterations;
            bs_analytics.discarded += static_cast<int>(total_candidates) - static_cast<int>(composited_beam_.size());
        }

        if (composited_beam_.empty()) {
            return false;
        }
        beam.swap(composited_beam_);
        composited_beam_.clear();
        return true;
    }

    std::pair<T, bool> next() {
        const bool advanced = step();
        return {beam.front(), advanced};
    }
};
