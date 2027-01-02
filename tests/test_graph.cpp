#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <vector>

#include "graph.hpp"

namespace {
    template<class T>
    void AssertValidCycle(const std::vector<std::vector<graph::edge<T>>> &G,
                          const std::vector<graph::edge<T>> &cycle) {
        ASSERT_FALSE(cycle.empty());
        for (std::size_t i = 0; i < cycle.size(); ++i) {
            const auto &e = cycle[i];
            const auto &next = cycle[(i + 1) % cycle.size()];
            EXPECT_EQ(e.to, next.from) << "Broken cycle link at index " << i;
            ASSERT_GE(e.from, 0);
            ASSERT_LT(e.from, static_cast<int>(G.size()));
            bool found = false;
            for (const auto &ge: G[e.from]) {
                if (ge.from == e.from && ge.to == e.to && ge.val == e.val) {
                    found = true;
                    break;
                }
            }
            EXPECT_TRUE(found) << "Cycle edge (" << e.from << " -> " << e.to << ") not in graph";
        }
    }

    TEST(GraphTest, EdgeConstructors) {
        graph::edge<int> def;
        EXPECT_EQ(def.from, -1);
        EXPECT_EQ(def.to, -1);
        EXPECT_EQ(def.val, -1);

        graph::edge<long long> e(2, 5, 100LL);
        EXPECT_EQ(e.from, 2);
        EXPECT_EQ(e.to, 5);
        EXPECT_EQ(e.val, 100LL);
    }

    TEST(GraphTest, DirectedCycleDetection) {
        // Empty graph
        {
            std::vector<std::vector<graph::edge<int>>> G;
            EXPECT_TRUE(graph::directed::detect_cycle(G).empty());
        }

        // DAG (diamond) -> no cycle
        {
            std::vector<std::vector<graph::edge<int>>> G(4);
            G[0].emplace_back(0, 1, 1);
            G[0].emplace_back(0, 2, 1);
            G[1].emplace_back(1, 3, 1);
            G[2].emplace_back(2, 3, 1);
            EXPECT_TRUE(graph::directed::detect_cycle(G).empty());
        }

        // Self-loop
        {
            std::vector<std::vector<graph::edge<int>>> G(2);
            G[1].emplace_back(1, 1, 7);
            const auto cycle = graph::directed::detect_cycle(G);
            ASSERT_EQ(cycle.size(), 1u);
            AssertValidCycle(G, cycle);
            EXPECT_EQ(cycle[0].from, 1);
            EXPECT_EQ(cycle[0].to, 1);
        }

        // 2-cycle (0 <-> 1)
        {
            std::vector<std::vector<graph::edge<int>>> G(2);
            G[0].emplace_back(0, 1, 10);
            G[1].emplace_back(1, 0, 20);
            const auto cycle = graph::directed::detect_cycle(G);
            ASSERT_EQ(cycle.size(), 2u);
            AssertValidCycle(G, cycle);
        }

        // Disconnected graph: component 0-1 is acyclic, component 2-3-4 has a 3-cycle with tail
        {
            std::vector<std::vector<graph::edge<int>>> G(6);
            G[0].emplace_back(0, 1, 1);
            G[2].emplace_back(2, 3, 1);
            G[3].emplace_back(3, 4, 2);
            G[4].emplace_back(4, 5, 3);
            G[5].emplace_back(5, 3, 4);
            const auto cycle = graph::directed::detect_cycle(G);
            ASSERT_EQ(cycle.size(), 3u);
            AssertValidCycle(G, cycle);
        }
    }

    TEST(GraphTest, UndirectedCycleDetection) {
        auto add_undirected = [](std::vector<std::vector<graph::edge<int>>> &G, int u, int v, int w = 1) {
            G[u].emplace_back(u, v, w);
            G[v].emplace_back(v, u, w);
        };

        // Empty graph
        {
            std::vector<std::vector<graph::edge<int>>> G;
            EXPECT_TRUE(graph::undirected::detect_cycle(G).empty());
        }

        // Forest (no cycle)
        {
            std::vector<std::vector<graph::edge<int>>> G(6);
            add_undirected(G, 0, 1);
            add_undirected(G, 1, 2);
            add_undirected(G, 3, 4);
            add_undirected(G, 4, 5);
            EXPECT_TRUE(graph::undirected::detect_cycle(G).empty());
        }

        // Triangle with hanging branch
        {
            std::vector<std::vector<graph::edge<int>>> G(5);
            add_undirected(G, 0, 1);
            add_undirected(G, 1, 2);
            add_undirected(G, 2, 3);
            add_undirected(G, 3, 1);
            add_undirected(G, 3, 4);
            const auto cycle = graph::undirected::detect_cycle(G);
            ASSERT_EQ(cycle.size(), 3u);
            AssertValidCycle(G, cycle);
        }

        // Disconnected graph with 4-cycle in second component
        {
            std::vector<std::vector<graph::edge<int>>> G(7);
            add_undirected(G, 0, 1);
            add_undirected(G, 1, 2);
            add_undirected(G, 3, 4);
            add_undirected(G, 4, 5);
            add_undirected(G, 5, 6);
            add_undirected(G, 6, 3);
            const auto cycle = graph::undirected::detect_cycle(G);
            ASSERT_EQ(cycle.size(), 4u);
            AssertValidCycle(G, cycle);
        }
    }

    TEST(GraphTest, CycleDetectorInitReuseWithLongLong) {
        std::vector<std::vector<graph::edge<long long>>> g1(3);
        g1[0].emplace_back(0, 1, 100LL);
        g1[1].emplace_back(1, 2, 200LL);

        graph::cycle_detector<long long> detector(g1);
        EXPECT_TRUE(detector.detect(false).empty());

        std::vector<std::vector<graph::edge<long long>>> g2(3);
        g2[0].emplace_back(0, 1, 10LL);
        g2[1].emplace_back(1, 2, 20LL);
        g2[2].emplace_back(2, 0, 30LL);

        detector.init(g2);
        const auto cycle = detector.detect(false);
        ASSERT_EQ(cycle.size(), 3u);
        AssertValidCycle(g2, cycle);
    }

    TEST(GraphTest, FunctionalGraphDetectCycle) {
        auto verify_functional_cycle = [](const std::vector<int> &g, const std::vector<int> &cycle) {
            ASSERT_FALSE(cycle.empty());
            std::set<int> uniq(cycle.begin(), cycle.end());
            EXPECT_EQ(uniq.size(), cycle.size());
            for (std::size_t i = 0; i < cycle.size(); ++i) {
                EXPECT_EQ(g[cycle[i]], cycle[(i + 1) % cycle.size()]);
            }
        };

        // Single vertex self-loop
        {
            const std::vector<int> g = {0};
            const auto cycle = graph::functional::detect_cycle(g);
            EXPECT_EQ(cycle, (std::vector<int>{0}));
        }

        // Pure 3-cycle: 0 -> 1 -> 2 -> 0
        {
            const std::vector<int> g = {1, 2, 0};
            const auto cycle = graph::functional::detect_cycle(g);
            EXPECT_EQ(cycle.size(), 3u);
            verify_functional_cycle(g, cycle);
        }

        // Rho-shaped graph: 0 -> 1 -> 2 -> 3 -> 4 -> 2
        {
            const std::vector<int> g = {1, 2, 3, 4, 2};
            const auto cycle = graph::functional::detect_cycle(g);
            EXPECT_EQ(cycle.size(), 3u);
            verify_functional_cycle(g, cycle);
            const std::set<int> cycle_set(cycle.begin(), cycle.end());
            EXPECT_EQ(cycle_set, (std::set<int>{2, 3, 4}));
        }
    }
} // namespace
