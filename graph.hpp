#pragma once
#include <algorithm>
#include <cassert>
#include <vector>

#include "typings.hpp"

namespace graph {
    /**
     * @tparam T 辺の値型。デフォルトコンストラクタを利用するため、
     *            -1 から暗黙変換可能な型である必要があります。
     */
    template<class T>
    struct edge {
        int from, to;
        T val;

        explicit edge(int f = -1, int t = -1, T v = -1) : from(f), to(t), val(v) {
        }
    };

    template<class T>
    struct cycle_detector {
        const std::vector<std::vector<edge<T>>> *G = nullptr;
        std::vector<bool> seen, finished;
        std::vector<edge<T>> history;

        cycle_detector() = default;
        explicit cycle_detector(const std::vector<std::vector<edge<T>>> &g) { init(g); }
        explicit cycle_detector(const std::vector<std::vector<edge<T>>> &&) = delete;

        void init(const std::vector<std::vector<edge<T>>> &g) {
            G = &g;
            seen.assign(g.size(), false);
            finished.assign(g.size(), false);
            history.clear();
        }

        void init(const std::vector<std::vector<edge<T>>> &&) = delete;

        int dfs(int v, const edge<T> &e, bool no_rev = true) {
            assert(G != nullptr);
            seen[v] = true;
            history.push_back(e);
            for (const auto &e2: (*G)[v]) {
                if ((no_rev && e2.to == e.from) || finished[e2.to]) continue;
                if (seen[e2.to]) {
                    history.push_back(e2);
                    return e2.to;
                }
                if (int pos = dfs(e2.to, e2, no_rev); pos != -1) return pos;
            }
            finished[v] = true;
            history.pop_back();
            return -1;
        }

        std::vector<edge<T>> reconstruct(int pos) {
            std::vector<edge<T>> cyc;
            while (!history.empty()) {
                const auto e = history.back();
                history.pop_back();
                cyc.push_back(e);
                if (e.from == pos) break;
            }
            std::ranges::reverse(cyc);
            return cyc;
        }

        /**
         * @param is_prohibit_reverse false = directed
         * @return std::vector<edge<T>>
         */
        std::vector<edge<T>> detect(bool is_prohibit_reverse) {
            assert(G != nullptr);
            for (int v = 0; v < static_cast<int>(G->size()); ++v) {
                if (seen[v]) continue;
                history.clear();
                if (int pos = dfs(v, edge<T>(), is_prohibit_reverse); pos != -1) return reconstruct(pos);
            }
            return {};
        }
    };
}

// https://drken1215.hatenablog.com/entry/2023/05/20/200517
namespace graph::functional {
    /**
     * @param graph 各頂点からちょうど1つの頂点へ向かう functional graph。
     *              空のグラフ、および各要素が有効な頂点番号を指さない入力は未定義です。
     */
    inline std::vector<int> detect_cycle(const std::vector<int> &g) {
        int s = g[0], f = g[g[0]];
        while (s != f) s = g[s], f = g[g[f]];
        std::vector<int> res;
        int st = s;
        do {
            res.push_back(s);
            s = g[s];
        } while (s != st);
        return res;
    }
}

namespace graph::directed {
    inline std::vector<edge<int>> detect_cycle(const std::vector<std::vector<edge<int>>> &g) {
        return cycle_detector(g).detect(false);
    }
}

namespace graph::undirected {
    /**
     * atcoder/dsu を利用することも検討してください
     *
     * 親頂点への辺は頂点番号だけで除外するため、多重辺を含むグラフには対応していません。
     */
    inline std::vector<edge<int>> detect_cycle(const std::vector<std::vector<edge<int>>> &g) {
        return cycle_detector(g).detect(true);
    }
}
