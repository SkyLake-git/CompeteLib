#pragma once
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include "typings.hpp"
#include "vector.hpp"

/**
 * 二次元空間にある点群に対して、以下の操作を高速に行える k-d 木
 * - 指定位置から一定距離内の点を全て列挙: O(sqrt(N) + k)
 * - 指定位置から一定距離内で最も近い点を取得: 平均 O(log N)
 * - 指定位置から最も近い点を取得: 平均 O(log N)
 *
 * 初回クエリ時（または明示的な build() 呼び出し時）に O(N log N) で平衡木を構築し、
 * 構築後の動的追加に対しては Scapegoat 方式の部分再構築（償却 O(log^2 N)）で平衡性を維持します。
 *
 * @tparam T @see {vec2}
 */
template<Arithmetic T>
struct kd_tree {
protected:
    struct node {
        unsigned int point_id{};
        int left = -1;
        int right = -1;
        int size = 1;
        bool split_y = false;
        T min_x{};
        T max_x{};
        T min_y{};
        T max_y{};
    };

    template<Arithmetic R>
    using dist_t = std::conditional_t<
        std::is_floating_point_v<T> || std::is_floating_point_v<R>,
        long double,
        long long
    >;

    std::vector<vec2<T>> points;
    mutable std::vector<node> nodes;
    mutable std::vector<unsigned int> pending;
    mutable int root = -1;

private:
    static int subtree_size(int u, const std::vector<node> &ns) {
        return u == -1 ? 0 : ns[u].size;
    }

    int build_into(const std::vector<int> &node_ids, std::vector<unsigned int> &point_ids, int l, int r) const {
        if (l >= r) return -1;

        T min_x = points[point_ids[l]].x;
        T max_x = min_x;
        T min_y = points[point_ids[l]].y;
        T max_y = min_y;
        for (int i = l + 1; i < r; ++i) {
            const vec2<T> &p = points[point_ids[i]];
            if (p.x < min_x) min_x = p.x;
            if (p.x > max_x) max_x = p.x;
            if (p.y < min_y) min_y = p.y;
            if (p.y > max_y) max_y = p.y;
        }

        const bool split_y = (static_cast<long double>(max_y) - static_cast<long double>(min_y)) >
                             (static_cast<long double>(max_x) - static_cast<long double>(min_x));
        const int mid = l + (r - l) / 2;

        std::nth_element(
            point_ids.begin() + l,
            point_ids.begin() + mid,
            point_ids.begin() + r,
            [&](unsigned int a, unsigned int b) {
                if (split_y) {
                    return points[a].y != points[b].y
                               ? points[a].y < points[b].y
                               : points[a].x < points[b].x;
                }
                return points[a].x != points[b].x
                           ? points[a].x < points[b].x
                           : points[a].y < points[b].y;
            }
        );

        const int u = node_ids[mid];
        node &nd = nodes[u];
        nd.point_id = point_ids[mid];
        nd.size = r - l;
        nd.split_y = split_y;
        nd.min_x = min_x;
        nd.max_x = max_x;
        nd.min_y = min_y;
        nd.max_y = max_y;
        nd.left = build_into(node_ids, point_ids, l, mid);
        nd.right = build_into(node_ids, point_ids, mid + 1, r);
        return u;
    }

    void collect_subtree(int u, std::vector<int> &node_ids, std::vector<unsigned int> &point_ids) const {
        if (u == -1) return;
        node_ids.push_back(u);
        point_ids.push_back(nodes[u].point_id);
        collect_subtree(nodes[u].left, node_ids, point_ids);
        collect_subtree(nodes[u].right, node_ids, point_ids);
    }

    int rebuild_subtree(int u) const {
        std::vector<int> node_ids;
        std::vector<unsigned int> point_ids;
        const int sz = nodes[u].size;
        node_ids.reserve(static_cast<std::size_t>(sz));
        point_ids.reserve(static_cast<std::size_t>(sz));
        collect_subtree(u, node_ids, point_ids);
        return build_into(node_ids, point_ids, 0, sz);
    }

    void insert_one(unsigned int pid) const {
        const vec2<T> &p = points[pid];
        const int nid = static_cast<int>(nodes.size());
        nodes.push_back(node{
            .point_id = pid,
            .left = -1,
            .right = -1,
            .size = 1,
            .split_y = false,
            .min_x = p.x,
            .max_x = p.x,
            .min_y = p.y,
            .max_y = p.y,
        });

        if (root == -1) {
            root = nid;
            return;
        }

        std::vector<std::pair<int, bool>> path;
        int cur = root;
        while (true) {
            node &nd = nodes[cur];
            ++nd.size;
            if (p.x < nd.min_x) nd.min_x = p.x;
            if (p.x > nd.max_x) nd.max_x = p.x;
            if (p.y < nd.min_y) nd.min_y = p.y;
            if (p.y > nd.max_y) nd.max_y = p.y;

            const vec2<T> &cur_p = points[nd.point_id];
            const bool go_right = nd.split_y ? (p.y >= cur_p.y) : (p.x >= cur_p.x);
            path.emplace_back(cur, go_right);

            int &child = go_right ? nd.right : nd.left;
            if (child == -1) {
                nodes[nid].split_y = !nd.split_y;
                child = nid;
                break;
            }
            cur = child;
        }

        for (std::size_t i = 0; i < path.size(); ++i) {
            const int u = path[i].first;
            const int sz = nodes[u].size;
            if (sz < 8) continue;
            const int max_child = std::max(subtree_size(nodes[u].left, nodes), subtree_size(nodes[u].right, nodes));
            if (max_child * 4 > sz * 3) {
                const int new_root = rebuild_subtree(u);
                if (i == 0) {
                    root = new_root;
                } else {
                    const auto [parent, went_right] = path[i - 1];
                    if (went_right) nodes[parent].right = new_root;
                    else nodes[parent].left = new_root;
                }
                break;
            }
        }
    }

    void ensure_built() const {
        if (pending.empty()) return;
        if (root == -1 || pending.size() * 2 >= nodes.size()) {
            build();
            return;
        }
        for (unsigned int pid: pending) {
            insert_one(pid);
        }
        pending.clear();
    }

    template<DistanceAlgo C, Arithmetic D>
    D calc_bbox_distance(const vec2<T> &position, const node &nd) const {
        D dx = 0;
        if (position.x < nd.min_x) {
            dx = static_cast<D>(nd.min_x) - static_cast<D>(position.x);
        } else if (position.x > nd.max_x) {
            dx = static_cast<D>(position.x) - static_cast<D>(nd.max_x);
        }

        D dy = 0;
        if (position.y < nd.min_y) {
            dy = static_cast<D>(nd.min_y) - static_cast<D>(position.y);
        } else if (position.y > nd.max_y) {
            dy = static_cast<D>(position.y) - static_cast<D>(nd.max_y);
        }

        if constexpr (C == Euclidean) {
            return dx * dx + dy * dy;
        } else if constexpr (C == Manhattan) {
            return dx + dy;
        } else {
            static_assert(C == Euclidean || C == Manhattan, "Unsupported distance algorithm");
            throw std::runtime_error("");
        }
    }

    template<DistanceAlgo C, Arithmetic D>
    bool is_bbox_inside(const vec2<T> &position, const node &nd, D range, D limit) const {
        const D dx = std::max(
            std::abs(static_cast<D>(position.x) - static_cast<D>(nd.min_x)),
            std::abs(static_cast<D>(position.x) - static_cast<D>(nd.max_x))
        );
        const D dy = std::max(
            std::abs(static_cast<D>(position.y) - static_cast<D>(nd.min_y)),
            std::abs(static_cast<D>(position.y) - static_cast<D>(nd.max_y))
        );
        if (dx > range || dy > range) return false;
        if constexpr (C == Euclidean) {
            return dx * dx + dy * dy <= limit;
        } else if constexpr (C == Manhattan) {
            return dx + dy <= limit;
        } else {
            static_assert(C == Euclidean || C == Manhattan, "Unsupported distance algorithm");
            throw std::runtime_error("");
        }
    }

    void collect_all_points(int u, std::vector<unsigned int> &res) const {
        if (u == -1) return;
        res.push_back(nodes[u].point_id);
        collect_all_points(nodes[u].left, res);
        collect_all_points(nodes[u].right, res);
    }

    template<DistanceAlgo C, Arithmetic D>
    void search_range(int u, const vec2<T> &position, D range, D limit, std::vector<unsigned int> &res) const {
        if (u == -1) return;
        const node &nd = nodes[u];
        if (calc_bbox_distance<C, D>(position, nd) > limit) return;
        if (is_bbox_inside<C, D>(position, nd, range, limit)) {
            collect_all_points(u, res);
            return;
        }

        if (calc_vec_distance<C, T, D>(position, points[nd.point_id]) <= limit) {
            res.push_back(nd.point_id);
        }
        search_range<C, D>(nd.left, position, range, limit, res);
        search_range<C, D>(nd.right, position, range, limit, res);
    }

    template<DistanceAlgo C, Arithmetic D, bool CollectTies, bool HasLimit, class Visit>
    void search_nearest_dfs(int u, const vec2<T> &position, D limit,
                            D &best, bool &found, Visit &on_candidate) const {
        if (u == -1) return;
        const node &nd = nodes[u];

        const D dist = calc_vec_distance<C, T, D>(position, points[nd.point_id]);
        if (!HasLimit || dist <= limit) {
            if (!found || dist < best) {
                best = dist;
                found = true;
                on_candidate(nd.point_id, dist, true);
            } else if constexpr (CollectTies) {
                if (dist == best) {
                    on_candidate(nd.point_id, dist, false);
                }
            }
        }

        const int l = nd.left;
        const int r = nd.right;
        const D dl = (l != -1) ? calc_bbox_distance<C, D>(position, nodes[l]) : std::numeric_limits<D>::max();
        const D dr = (r != -1) ? calc_bbox_distance<C, D>(position, nodes[r]) : std::numeric_limits<D>::max();

        auto should_visit = [&](int child, D d_child) -> bool {
            if (child == -1) return false;
            if constexpr (HasLimit) {
                if (d_child > limit) return false;
            }
            if (!found) return true;
            if constexpr (CollectTies) {
                return d_child <= best;
            } else {
                return d_child < best;
            }
        };

        int first = l, second = r;
        D d_first = dl, d_second = dr;
        if (dr < dl) {
            std::swap(first, second);
            std::swap(d_first, d_second);
        }

        if (should_visit(first, d_first)) {
            search_nearest_dfs<C, D, CollectTies, HasLimit>(first, position, limit, best, found, on_candidate);
        }
        if (should_visit(second, d_second)) {
            search_nearest_dfs<C, D, CollectTies, HasLimit>(second, position, limit, best, found, on_candidate);
        }
    }

    template<DistanceAlgo C, Arithmetic D>
    static D to_limit(D range) {
        if constexpr (C == Euclidean) {
            return range * range;
        } else if constexpr (C == Manhattan) {
            return range;
        } else {
            static_assert(C == Euclidean || C == Manhattan, "Unsupported distance algorithm");
            throw std::runtime_error("");
        }
    }

public:
    kd_tree() = default;

    [[nodiscard]] std::size_t size() const {
        return points.size();
    }

    [[nodiscard]] bool empty() const {
        return points.empty();
    }

    [[nodiscard]] const vec2<T> &get_point(unsigned int index) const {
        return points.at(index);
    }

    unsigned int add_point(const vec2<T> &v) {
        const unsigned int id = static_cast<unsigned int>(points.size());
        points.push_back(v);
        pending.push_back(id);
        return id;
    }

    void build() const {
        pending.clear();
        const int n = static_cast<int>(points.size());
        if (n == 0) {
            nodes.clear();
            root = -1;
            return;
        }
        nodes.resize(static_cast<std::size_t>(n));
        std::vector<int> node_ids(static_cast<std::size_t>(n));
        std::vector<unsigned int> point_ids(static_cast<std::size_t>(n));
        std::iota(node_ids.begin(), node_ids.end(), 0);
        std::iota(point_ids.begin(), point_ids.end(), 0u);
        root = build_into(node_ids, point_ids, 0, n);
    }

    template<DistanceAlgo C, Arithmetic R>
    std::vector<unsigned int> query_range(const vec2<T> &position, R range) const {
        std::vector<unsigned int> res;
        if (points.empty() || range < 0) return res;
        ensure_built();

        using D = dist_t<R>;
        const D d_range = static_cast<D>(range);
        const D limit = to_limit<C>(d_range);
        search_range<C, D>(root, position, d_range, limit, res);
        return res;
    }

    template<DistanceAlgo C, Arithmetic R>
    std::vector<unsigned int> query_range_nearest(const vec2<T> &position, R range) const {
        std::vector<unsigned int> res;
        if (points.empty() || range < 0) return res;
        ensure_built();

        using D = dist_t<R>;
        const D limit = to_limit<C>(static_cast<D>(range));
        D best = limit;
        bool found = false;
        auto on_candidate = [&](unsigned int p, D /*dist*/, bool is_new_best) {
            if (is_new_best) res.clear();
            res.push_back(p);
        };
        if (calc_bbox_distance<C, D>(position, nodes[root]) <= limit) {
            search_nearest_dfs<C, D, true, true>(root, position, limit, best, found, on_candidate);
        }
        return res;
    }

    template<DistanceAlgo C, Arithmetic R>
    std::optional<unsigned int> get_range_nearest(const vec2<T> &position, R range) const {
        if (points.empty() || range < 0) return std::nullopt;
        ensure_built();

        using D = dist_t<R>;
        const D limit = to_limit<C>(static_cast<D>(range));
        D best = limit;
        bool found = false;
        unsigned int res = 0;
        auto on_candidate = [&](unsigned int p, D /*dist*/, bool /*is_new_best*/) {
            res = p;
        };
        if (calc_bbox_distance<C, D>(position, nodes[root]) <= limit) {
            search_nearest_dfs<C, D, false, true>(root, position, limit, best, found, on_candidate);
        }
        if (!found) return std::nullopt;
        return res;
    }

    template<DistanceAlgo C>
    std::vector<unsigned int> query_nearest(const vec2<T> &position) const {
        std::vector<unsigned int> res;
        if (points.empty()) return res;
        ensure_built();

        using D = dist_t<T>;
        D best = std::numeric_limits<D>::max();
        bool found = false;
        auto on_candidate = [&](unsigned int p, D /*dist*/, bool is_new_best) {
            if (is_new_best) res.clear();
            res.push_back(p);
        };
        search_nearest_dfs<C, D, true, false>(root, position, best, best, found, on_candidate);
        return res;
    }

    template<DistanceAlgo C>
    std::optional<unsigned int> get_nearest(const vec2<T> &position) const {
        if (points.empty()) return std::nullopt;
        ensure_built();

        using D = dist_t<T>;
        D best = std::numeric_limits<D>::max();
        bool found = false;
        unsigned int res = 0;
        auto on_candidate = [&](unsigned int p, D /*dist*/, bool /*is_new_best*/) {
            res = p;
        };
        search_nearest_dfs<C, D, false, false>(root, position, best, best, found, on_candidate);
        if (!found) return std::nullopt;
        return res;
    }
};

/**
 * Union-Find
 *
 * https://github.com/ei1333/library/blob/master/structure/union-find/union-find.hpp
 * Licensed under the Unlicense, Modified from the original
 */
struct union_find {
    std::vector<int> data;

    union_find() = default;

    explicit union_find(std::size_t sz) : data(sz, -1) {
    }

    // x と y を unite する
    bool unite(int x, int y) {
        x = find(x), y = find(y);
        if (x == y) return false;
        if (data[x] > data[y]) std::swap(x, y);
        data[x] += data[y];
        data[y] = x;
        return true;
    }

    // k の属する集合の代表元
    int find(int k) {
        if (data[k] < 0) return (k);
        return data[k] = find(data[k]);
    }

    // k の属する集合の要素数
    int size(int k) { return -data[find(k)]; }

    // x と y が同じ集合に属しているか
    bool same(int x, int y) { return find(x) == find(y); }

    // 全ての集合に含まれる要素を列挙 (要素は昇順、集合の順番は未定義)
    std::vector<std::vector<int>> groups() {
        int n = static_cast<int>(data.size());
        std::vector<std::vector<int>> ret(n);
        for (int i = 0; i < n; i++) {
            ret[find(i)].emplace_back(i);
        }
        std::erase_if(ret, [&](const std::vector<int> &v) { return v.empty(); });
        return ret;
    }
};

namespace detail {
    struct implicit_treap_default_tag {};
    struct implicit_treap_empty {};
}

/**
 * 反転・モノイド集約対応 Implicit Treap (配列ライクな乱択平衡二分探索木)
 *
 * 以下の 2 通りのテンプレート指定に対応します:
 * 1. implicit_treap<S>:
 *    動的配列 (insert / erase / reverse / rotate / get / set / lower_bound / upper_bound)
 * 2. implicit_treap<S, op, e>:
 *    モノイド区間積 + 木上二分探索 (prod / all_prod / max_right / min_left)
 *
 * - op(a, b) は結合的かつ非可換でも利用可能 (反転時は要素列の並びのみ反転し、各ノードに正順・逆順集約を保持)
 * - 構築 / to_vector: O(N)、all_prod / 全区間 reverse: O(1)、その他の基本操作: 期待 O(log N)
 */
template<
    class S,
    auto op = detail::implicit_treap_default_tag{},
    auto e = detail::implicit_treap_default_tag{}
>
struct implicit_treap {
    static constexpr bool has_monoid = !std::is_same_v<decltype(op), detail::implicit_treap_default_tag>;
    static constexpr bool has_e = !std::is_same_v<decltype(e), detail::implicit_treap_default_tag>;

    static_assert(has_monoid == has_e, "implicit_treap: both op and e must be provided together");
    static_assert([] {
        if constexpr (has_monoid) {
            return std::is_invocable_r_v<S, decltype(op), S, S> &&
                   std::is_invocable_r_v<S, decltype(e)>;
        }
        return true;
    }(), "implicit_treap: op must be invocable as S(S, S) and e as S()");

private:
    using acc_storage_t = std::conditional_t<has_monoid, S, detail::implicit_treap_empty>;

    static acc_storage_t make_acc(const S &v) {
        if constexpr (has_monoid) {
            return v;
        } else {
            (void)v;
            return {};
        }
    }

    struct node {
        S val;
        [[no_unique_address]] acc_storage_t acc;
        [[no_unique_address]] acc_storage_t rev_acc;
        std::uint64_t priority;
        int l = -1;
        int r = -1;
        int cnt = 1;
        bool rev = false;

        node(S v, std::uint64_t prio)
            : val(std::move(v)),
              acc(make_acc(val)),
              rev_acc(make_acc(val)),
              priority(prio) {
        }
    };

    mutable std::vector<node> nodes;
    std::vector<int> free_list;
    mutable int root = -1;
    mutable std::uint64_t rng_state = 0x9e3779b97f4a7c15ULL;

    std::uint64_t next_priority() const {
        std::uint64_t z = (rng_state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    int cnt(int u) const {
        return u == -1 ? 0 : nodes[u].cnt;
    }

    int alloc_node(S val) {
        const std::uint64_t prio = next_priority();
        if (!free_list.empty()) {
            const int nid = free_list.back();
            free_list.pop_back();
            nodes[nid] = node(std::move(val), prio);
            return nid;
        }
        const int nid = static_cast<int>(nodes.size());
        nodes.emplace_back(std::move(val), prio);
        return nid;
    }

    void free_node(int u) {
        if (u == -1) return;
        nodes[u].l = -1;
        nodes[u].r = -1;
        free_list.push_back(u);
    }

    void free_subtree(int u) {
        if (u == -1) return;
        std::vector<int> st;
        st.push_back(u);
        while (!st.empty()) {
            const int cur = st.back();
            st.pop_back();
            if (nodes[cur].l != -1) st.push_back(nodes[cur].l);
            if (nodes[cur].r != -1) st.push_back(nodes[cur].r);
            nodes[cur].l = -1;
            nodes[cur].r = -1;
            free_list.push_back(cur);
        }
    }

    void apply_rev(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        if (nd.l == -1 && nd.r == -1) return;
        nd.rev = !nd.rev;
        if constexpr (has_monoid) {
            std::swap(nd.acc, nd.rev_acc);
        }
    }

    void push(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        if (nd.rev) {
            std::swap(nd.l, nd.r);
            if (nd.l != -1) apply_rev(nd.l);
            if (nd.r != -1) apply_rev(nd.r);
            nd.rev = false;
        }
    }

    void pull(int u) const {
        if (u == -1) return;
        node &nd = nodes[u];
        nd.cnt = 1 + cnt(nd.l) + cnt(nd.r);
        if constexpr (has_monoid) {
            S fwd = nd.val;
            S bwd = nd.val;
            if (nd.l != -1) {
                fwd = std::invoke(op, nodes[nd.l].acc, fwd);
                bwd = std::invoke(op, bwd, nodes[nd.l].rev_acc);
            }
            if (nd.r != -1) {
                fwd = std::invoke(op, fwd, nodes[nd.r].acc);
                bwd = std::invoke(op, nodes[nd.r].rev_acc, bwd);
            }
            nd.acc = std::move(fwd);
            nd.rev_acc = std::move(bwd);
        }
    }

    // u の部分木を先頭 k 個と残りに分割する
    std::pair<int, int> split(int u, int k) const {
        if (u == -1) return {-1, -1};
        if (k <= 0) return {-1, u};
        if (k >= nodes[u].cnt) return {u, -1};
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (k <= left_cnt) {
            auto [ll, lr] = split(nodes[u].l, k);
            nodes[u].l = lr;
            pull(u);
            return {ll, u};
        }
        auto [rl, rr] = split(nodes[u].r, k - left_cnt - 1);
        nodes[u].r = rl;
        pull(u);
        return {u, rr};
    }

    int merge(int l, int r) const {
        if (l == -1) return r;
        if (r == -1) return l;
        if (nodes[l].priority > nodes[r].priority) {
            push(l);
            nodes[l].r = merge(nodes[l].r, r);
            pull(l);
            return l;
        }
        push(r);
        nodes[r].l = merge(l, nodes[r].l);
        pull(r);
        return r;
    }

    // Cartesian tree の単調スタックで O(N) 構築
    int build_nodes(const std::vector<S> &v) {
        const std::size_t n = v.size();
        if (n == 0) return -1;
        const std::size_t need = n > free_list.size() ? n - free_list.size() : 0;
        if (nodes.size() + need > nodes.capacity()) {
            nodes.reserve(nodes.size() + need);
        }
        std::vector<int> st;
        st.reserve(n);
        for (const S &x : v) {
            const int nid = alloc_node(x);
            int last = -1;
            while (!st.empty() && nodes[st.back()].priority < nodes[nid].priority) {
                last = st.back();
                st.pop_back();
                pull(last);
            }
            nodes[nid].l = last;
            if (!st.empty()) {
                nodes[st.back()].r = nid;
            }
            st.push_back(nid);
        }
        int tree_root = -1;
        while (!st.empty()) {
            tree_root = st.back();
            st.pop_back();
            pull(tree_root);
        }
        return tree_root;
    }

    void set_dfs(int u, int p, S val) {
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (p < left_cnt) {
            set_dfs(nodes[u].l, p, std::move(val));
        } else if (p == left_cnt) {
            nodes[u].val = std::move(val);
        } else {
            set_dfs(nodes[u].r, p - left_cnt - 1, std::move(val));
        }
        pull(u);
    }

    S prod_dfs(int u, int l, int r) const requires has_monoid {
        if (u == -1 || l >= r) return std::invoke(e);
        if (l == 0 && r == nodes[u].cnt) return nodes[u].acc;
        push(u);
        const int left_cnt = cnt(nodes[u].l);
        if (r <= left_cnt) {
            return prod_dfs(nodes[u].l, l, r);
        }
        if (l > left_cnt) {
            return prod_dfs(nodes[u].r, l - left_cnt - 1, r - left_cnt - 1);
        }
        S res = nodes[u].val;
        if (l < left_cnt) {
            res = std::invoke(op, prod_dfs(nodes[u].l, l, left_cnt), res);
        }
        if (r > left_cnt + 1) {
            res = std::invoke(op, res, prod_dfs(nodes[u].r, 0, r - left_cnt - 1));
        }
        return res;
    }

    template<class Key, class Compare>
    int lower_bound_subtree(int u, const Key &key, Compare &comp) const {
        int cur = u;
        int res = 0;
        while (cur != -1) {
            push(cur);
            if (std::invoke(comp, nodes[cur].val, key)) {
                res += cnt(nodes[cur].l) + 1;
                cur = nodes[cur].r;
            } else {
                cur = nodes[cur].l;
            }
        }
        return res;
    }

    template<class Key, class Compare>
    int upper_bound_subtree(int u, const Key &key, Compare &comp) const {
        int cur = u;
        int res = 0;
        while (cur != -1) {
            push(cur);
            if (std::invoke(comp, key, nodes[cur].val)) {
                cur = nodes[cur].l;
            } else {
                res += cnt(nodes[cur].l) + 1;
                cur = nodes[cur].r;
            }
        }
        return res;
    }

public:
    implicit_treap() = default;

    explicit implicit_treap(int n)
        requires (has_monoid || std::default_initializable<S>) {
        assert(n >= 0);
        if (n == 0) return;
        std::vector<S> init;
        init.reserve(static_cast<std::size_t>(n));
        if constexpr (has_monoid) {
            for (int i = 0; i < n; ++i) {
                init.push_back(std::invoke(e));
            }
        } else {
            init.resize(static_cast<std::size_t>(n));
        }
        root = build_nodes(init);
    }

    explicit implicit_treap(int n, const S &val) {
        assert(n >= 0);
        if (n == 0) return;
        std::vector<S> init(static_cast<std::size_t>(n), val);
        root = build_nodes(init);
    }

    explicit implicit_treap(const std::vector<S> &v) {
        if (!v.empty()) {
            root = build_nodes(v);
        }
    }

    [[nodiscard]] int size() const {
        return cnt(root);
    }

    [[nodiscard]] bool empty() const {
        return root == -1;
    }

    void reserve(std::size_t n) {
        nodes.reserve(n);
    }

    void clear() {
        nodes.clear();
        free_list.clear();
        root = -1;
    }

    // 位置 p の要素を取得: 期待 O(log N)
    [[nodiscard]] S get(int p) const {
        assert(0 <= p && p < size());
        int cur = root;
        while (true) {
            push(cur);
            const int left_cnt = cnt(nodes[cur].l);
            if (p < left_cnt) {
                cur = nodes[cur].l;
            } else if (p == left_cnt) {
                return nodes[cur].val;
            } else {
                p -= left_cnt + 1;
                cur = nodes[cur].r;
            }
        }
    }

    [[nodiscard]] S operator[](int p) const {
        return get(p);
    }

    [[nodiscard]] S front() const {
        return get(0);
    }

    [[nodiscard]] S back() const {
        return get(size() - 1);
    }

    // 位置 p の要素を val に書き換え: 期待 O(log N)
    void set(int p, S val) {
        assert(0 <= p && p < size());
        set_dfs(root, p, std::move(val));
    }

    // 位置 p の直前に val を挿入 (0 <= p <= size()): 期待 O(log N)
    void insert(int p, S val) {
        assert(0 <= p && p <= size());
        const int nid = alloc_node(std::move(val));
        auto [t1, t2] = split(root, p);
        root = merge(merge(t1, nid), t2);
    }

    // 位置 p の直前に列 v を一括挿入: 期待 O(|v| + log N)
    void insert_range(int p, const std::vector<S> &v) {
        assert(0 <= p && p <= size());
        if (v.empty()) return;
        const int mid = build_nodes(v);
        auto [t1, t2] = split(root, p);
        root = merge(merge(t1, mid), t2);
    }

    void push_back(S val) {
        const int nid = alloc_node(std::move(val));
        root = merge(root, nid);
    }

    void push_front(S val) {
        const int nid = alloc_node(std::move(val));
        root = merge(nid, root);
    }

    // 位置 p の要素を削除して返す: 期待 O(log N)
    S erase(int p) {
        assert(0 <= p && p < size());
        auto [t1, t23] = split(root, p);
        auto [t2, t3] = split(t23, 1);
        S val = std::move(nodes[t2].val);
        free_node(t2);
        root = merge(t1, t3);
        return val;
    }

    // 区間 [l, r) を一括削除: 期待 O((r - l) + log N)
    void erase_range(int l, int r) {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return;
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        free_subtree(t2);
        root = merge(t1, t3);
    }

    S pop_back() {
        return erase(size() - 1);
    }

    S pop_front() {
        return erase(0);
    }

    // 区間 [l, r) を反転: 期待 O(log N) (全区間は O(1))
    void reverse(int l, int r) {
        assert(0 <= l && l <= r && r <= size());
        if (r - l <= 1) return;
        if (l == 0 && r == size()) {
            apply_rev(root);
            return;
        }
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        apply_rev(t2);
        root = merge(t1, merge(t2, t3));
    }

    // 列全体を反転: O(1)
    void reverse() {
        apply_rev(root);
    }

    // 区間 [l, r) の先頭が m になるよう左巡回シフト (std::rotate 互換): 期待 O(log N)
    void rotate(int l, int m, int r) {
        assert(0 <= l && l <= m && m <= r && r <= size());
        if (l == m || m == r) return;
        auto [t1, t234] = split(root, l);
        auto [t2, t34] = split(t234, m - l);
        auto [t3, t4] = split(t34, r - m);
        root = merge(merge(t1, t3), merge(t2, t4));
    }

    // 区間 [l, r) のモノイド積を取得: 期待 O(log N) (全区間・空区間は O(1))
    [[nodiscard]] S prod(int l, int r) const requires has_monoid {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return std::invoke(e);
        if (l == 0 && r == size()) return nodes[root].acc;
        return prod_dfs(root, l, r);
    }

    // 列全体のモノイド積を取得: O(1)
    [[nodiscard]] S all_prod() const requires has_monoid {
        return root == -1 ? std::invoke(e) : nodes[root].acc;
    }

    // pred(prod(l, r)) == true かつ (r == size() || !pred(prod(l, r + 1))) となる r を返す: 期待 O(log N)
    template<class Pred>
        requires (has_monoid && Predicate<Pred &, S>)
    [[nodiscard]] int max_right(int l, Pred &&pred) const {
        const int n = size();
        assert(0 <= l && l <= n);
        assert(std::invoke(pred, std::invoke(e)));
        if (l == n) return n;

        auto [t1, t2] = split(root, l);
        int len = 0;
        if (std::invoke(pred, nodes[t2].acc)) {
            len = nodes[t2].cnt;
        } else {
            int cur = t2;
            S acc = std::invoke(e);
            while (cur != -1) {
                push(cur);
                const int lc = nodes[cur].l;
                if (lc != -1) {
                    S nxt = std::invoke(op, acc, nodes[lc].acc);
                    if (!std::invoke(pred, nxt)) {
                        cur = lc;
                        continue;
                    }
                    acc = std::move(nxt);
                    len += nodes[lc].cnt;
                }
                S nxt = std::invoke(op, acc, nodes[cur].val);
                if (!std::invoke(pred, nxt)) {
                    break;
                }
                acc = std::move(nxt);
                ++len;
                cur = nodes[cur].r;
            }
        }
        root = merge(t1, t2);
        return l + len;
    }

    template<auto pred>
        requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int max_right(int l) const {
        return max_right(l, pred);
    }

    // pred(prod(l, r)) == true かつ (l == 0 || !pred(prod(l - 1, r))) となる l を返す: 期待 O(log N)
    template<class Pred>
        requires (has_monoid && Predicate<Pred &, S>)
    [[nodiscard]] int min_left(int r, Pred &&pred) const {
        assert(0 <= r && r <= size());
        assert(std::invoke(pred, std::invoke(e)));
        if (r == 0) return 0;

        auto [t1, t2] = split(root, r);
        int len = 0;
        if (std::invoke(pred, nodes[t1].acc)) {
            len = nodes[t1].cnt;
        } else {
            int cur = t1;
            S acc = std::invoke(e);
            while (cur != -1) {
                push(cur);
                const int rc = nodes[cur].r;
                if (rc != -1) {
                    S nxt = std::invoke(op, nodes[rc].acc, acc);
                    if (!std::invoke(pred, nxt)) {
                        cur = rc;
                        continue;
                    }
                    acc = std::move(nxt);
                    len += nodes[rc].cnt;
                }
                S nxt = std::invoke(op, nodes[cur].val, acc);
                if (!std::invoke(pred, nxt)) {
                    break;
                }
                acc = std::move(nxt);
                ++len;
                cur = nodes[cur].l;
            }
        }
        root = merge(t1, t2);
        return r - len;
    }

    template<auto pred>
        requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int min_left(int r) const {
        return min_left(r, pred);
    }

    // ソート済み列に対して !comp(a[i], key) となる最小のインデックス i (存在しなければ size()): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>>
        requires Predicate<Compare &, const S &, const Key &>
    [[nodiscard]] int lower_bound(const Key &key, Compare &&comp = {}) const {
        return lower_bound_subtree(root, key, comp);
    }

    // ソート済み区間 [l, r) に対して !comp(a[i], key) となる最小のインデックス i (存在しなければ r): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>>
        requires Predicate<Compare &, const S &, const Key &>
    [[nodiscard]] int lower_bound(int l, int r, const Key &key, Compare &&comp = {}) const {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return l;
        if (l == 0 && r == size()) return lower_bound_subtree(root, key, comp);
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        const int res = l + lower_bound_subtree(t2, key, comp);
        root = merge(t1, merge(t2, t3));
        return res;
    }

    // ソート済み列に対して comp(key, a[i]) となる最小のインデックス i (存在しなければ size()): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>>
        requires Predicate<Compare &, const Key &, const S &>
    [[nodiscard]] int upper_bound(const Key &key, Compare &&comp = {}) const {
        return upper_bound_subtree(root, key, comp);
    }

    // ソート済み区間 [l, r) に対して comp(key, a[i]) となる最小のインデックス i (存在しなければ r): 期待 O(log N)
    template<class Key = S, class Compare = std::less<>>
        requires Predicate<Compare &, const Key &, const S &>
    [[nodiscard]] int upper_bound(int l, int r, const Key &key, Compare &&comp = {}) const {
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return l;
        if (l == 0 && r == size()) return upper_bound_subtree(root, key, comp);
        auto [t1, t23] = split(root, l);
        auto [t2, t3] = split(t23, r - l);
        const int res = l + upper_bound_subtree(t2, key, comp);
        root = merge(t1, merge(t2, t3));
        return res;
    }

    // 現在の列を std::vector<S> として取り出す: O(N)
    [[nodiscard]] std::vector<S> to_vector() const {
        std::vector<S> res;
        res.reserve(static_cast<std::size_t>(size()));
        std::vector<std::pair<int, bool>> st;
        if (root != -1) st.emplace_back(root, false);
        while (!st.empty()) {
            auto [u, visited] = st.back();
            st.pop_back();
            if (visited) {
                res.push_back(nodes[u].val);
            } else {
                push(u);
                if (nodes[u].r != -1) st.emplace_back(nodes[u].r, false);
                st.emplace_back(u, true);
                if (nodes[u].l != -1) st.emplace_back(nodes[u].l, false);
            }
        }
        return res;
    }
};

/**
 * 常にソート順を維持する Implicit Treap (順序統計量・モノイド集約対応 multiset)
 *
 * すべての挿入・削除操作で Compare によるソート順を常に保ちます。
 * - k 番目アクセス (get / operator[])、insert / insert_unique / erase_one / erase_all / erase_at、
 *   lower_bound / upper_bound / contains / count をすべて期待 O(log N) で実行
 * - op, e を指定すると、ソート済み列上の区間集約 (prod / all_prod) や二分探索 (max_right / min_left) も利用可能
 */
template<
    class S,
    class Compare = std::less<>,
    auto op = detail::implicit_treap_default_tag{},
    auto e = detail::implicit_treap_default_tag{}
>
struct sorted_implicit_treap {
    static constexpr bool has_monoid = implicit_treap<S, op, e>::has_monoid;

    static_assert(
        Predicate<const Compare &, const S &, const S &>,
        "sorted_implicit_treap: Compare must be invocable as bool(const S &, const S &)"
    );

private:
    implicit_treap<S, op, e> tree;
    [[no_unique_address]] Compare comp{};

public:
    sorted_implicit_treap() = default;

    explicit sorted_implicit_treap(Compare c) : comp(std::move(c)) {
    }

    explicit sorted_implicit_treap(int n, const S &val, Compare c = {})
        : tree(n, val), comp(std::move(c)) {
    }

    explicit sorted_implicit_treap(std::vector<S> v, Compare c = {})
        : comp(std::move(c)) {
        std::stable_sort(v.begin(), v.end(), comp);
        tree = implicit_treap<S, op, e>(v);
    }

    [[nodiscard]] int size() const {
        return tree.size();
    }

    [[nodiscard]] bool empty() const {
        return tree.empty();
    }

    void reserve(std::size_t n) {
        tree.reserve(n);
    }

    void clear() {
        tree.clear();
    }

    // ソート順で p 番目の要素 (0-indexed) を取得: 期待 O(log N)
    [[nodiscard]] S get(int p) const {
        return tree.get(p);
    }

    [[nodiscard]] S operator[](int p) const {
        return tree.get(p);
    }

    [[nodiscard]] S front() const {
        return tree.front();
    }

    [[nodiscard]] S back() const {
        return tree.back();
    }

    // ソート順を保つ位置に安定挿入し、挿入位置を返す: 期待 O(log N)
    int insert(S val) {
        const int pos = tree.upper_bound(val, comp);
        tree.insert(pos, std::move(val));
        return pos;
    }

    // 等価な要素が存在しない場合のみ挿入し、挿入されたかを返す: 期待 O(log N)
    bool insert_unique(S val) {
        const int pos = tree.lower_bound(val, comp);
        if (pos < tree.size() && !std::invoke(comp, val, tree.get(pos))) {
            return false;
        }
        tree.insert(pos, std::move(val));
        return true;
    }

    // 複数要素をソート順を保って追加: 空なら O(|v| log |v|)、非空なら期待 O(|v| log(N + |v|))
    void insert_range(const std::vector<S> &v) {
        if (v.empty()) return;
        if (tree.empty()) {
            std::vector<S> sorted_v = v;
            std::stable_sort(sorted_v.begin(), sorted_v.end(), comp);
            tree = implicit_treap<S, op, e>(sorted_v);
            return;
        }
        tree.reserve(static_cast<std::size_t>(tree.size()) + v.size());
        for (const S &x : v) {
            insert(x);
        }
    }

    // key と等価な要素を 1 つ削除 (削除できたか返す): 期待 O(log N)
    template<class Key = S>
        requires (Predicate<const Compare &, const S &, const Key &> &&
                  Predicate<const Compare &, const Key &, const S &>)
    bool erase_one(const Key &key) {
        const int pos = tree.lower_bound(key, comp);
        if (pos == tree.size() || std::invoke(comp, key, tree.get(pos))) {
            return false;
        }
        tree.erase(pos);
        return true;
    }

    // key と等価な要素をすべて削除し、削除個数を返す: 期待 O(削除数 + log N)
    template<class Key = S>
        requires (Predicate<const Compare &, const S &, const Key &> &&
                  Predicate<const Compare &, const Key &, const S &>)
    int erase_all(const Key &key) {
        const int l = tree.lower_bound(key, comp);
        const int r = tree.upper_bound(key, comp);
        tree.erase_range(l, r);
        return r - l;
    }

    // ソート順で p 番目の要素を削除して返す: 期待 O(log N)
    S erase_at(int p) {
        return tree.erase(p);
    }

    // ソート順の区間 [l, r) を一括削除: 期待 O((r - l) + log N)
    void erase_range(int l, int r) {
        tree.erase_range(l, r);
    }

    S pop_front() {
        return tree.pop_front();
    }

    S pop_back() {
        return tree.pop_back();
    }

    // !comp(a[i], key) となる最小のインデックス (存在しなければ size()): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare &, const S &, const Key &>
    [[nodiscard]] int lower_bound(const Key &key) const {
        return tree.lower_bound(key, comp);
    }

    // 区間 [l, r) 内で !comp(a[i], key) となる最小のインデックス (存在しなければ r): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare &, const S &, const Key &>
    [[nodiscard]] int lower_bound(int l, int r, const Key &key) const {
        return tree.lower_bound(l, r, key, comp);
    }

    // comp(key, a[i]) となる最小のインデックス (存在しなければ size()): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare &, const Key &, const S &>
    [[nodiscard]] int upper_bound(const Key &key) const {
        return tree.upper_bound(key, comp);
    }

    // 区間 [l, r) 内で comp(key, a[i]) となる最小のインデックス (存在しなければ r): 期待 O(log N)
    template<class Key = S>
        requires Predicate<const Compare &, const Key &, const S &>
    [[nodiscard]] int upper_bound(int l, int r, const Key &key) const {
        return tree.upper_bound(l, r, key, comp);
    }

    // key と等価な要素が含まれるか判定: 期待 O(log N)
    template<class Key = S>
        requires (Predicate<const Compare &, const S &, const Key &> &&
                  Predicate<const Compare &, const Key &, const S &>)
    [[nodiscard]] bool contains(const Key &key) const {
        const int pos = tree.lower_bound(key, comp);
        return pos < tree.size() && !std::invoke(comp, key, tree.get(pos));
    }

    // key と等価な要素の個数を返す: 期待 O(log N)
    template<class Key = S>
        requires (Predicate<const Compare &, const S &, const Key &> &&
                  Predicate<const Compare &, const Key &, const S &>)
    [[nodiscard]] int count(const Key &key) const {
        return tree.upper_bound(key, comp) - tree.lower_bound(key, comp);
    }

    // ソート順の区間 [l, r) のモノイド積を取得: 期待 O(log N)
    [[nodiscard]] S prod(int l, int r) const requires has_monoid {
        return tree.prod(l, r);
    }

    // 全要素のモノイド積を取得: O(1)
    [[nodiscard]] S all_prod() const requires has_monoid {
        return tree.all_prod();
    }

    template<class Pred>
        requires (has_monoid && Predicate<Pred &, S>)
    [[nodiscard]] int max_right(int l, Pred &&pred) const {
        return tree.max_right(l, std::forward<Pred>(pred));
    }

    template<auto pred>
        requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int max_right(int l) const {
        return tree.template max_right<pred>(l);
    }

    template<class Pred>
        requires (has_monoid && Predicate<Pred &, S>)
    [[nodiscard]] int min_left(int r, Pred &&pred) const {
        return tree.min_left(r, std::forward<Pred>(pred));
    }

    template<auto pred>
        requires (has_monoid && Predicate<decltype(pred), S>)
    [[nodiscard]] int min_left(int r) const {
        return tree.template min_left<pred>(r);
    }

    [[nodiscard]] std::vector<S> to_vector() const {
        return tree.to_vector();
    }
};
