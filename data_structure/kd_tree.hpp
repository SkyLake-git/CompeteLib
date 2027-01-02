#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

#include "../typings.hpp"
#include "../vector.hpp"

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
        int left = -1, right = -1, size = 1;
        bool split_y = false;
        T min_x{}, max_x{}, min_y{}, max_y{};

        void expand(const vec2<T> &p) {
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y);
            max_y = std::max(max_y, p.y);
        }
    };

    template<Arithmetic R>
    using dist_t = std::conditional_t<std::is_floating_point_v < T>
    ||
    std::is_floating_point_v<R>
    ,
    long double
    ,
    long long
    >;

    std::vector<vec2<T>> points;
    mutable std::vector<node> nodes;
    mutable std::vector<unsigned int> pending;
    mutable int root = -1;

private:
    int sz(int u) const { return u == -1 ? 0 : nodes[u].size; }

    template<DistanceAlgo C, Arithmetic D>
    static D combine_dist(D dx, D dy) {
        static_assert(C == Euclidean || C == Manhattan, "Unsupported distance algorithm");
        if constexpr (C == Euclidean) return dx * dx + dy * dy;
        else return dx + dy;
    }

    template<DistanceAlgo C, Arithmetic D>
    static D to_limit(D range) {
        static_assert(C == Euclidean || C == Manhattan, "Unsupported distance algorithm");
        if constexpr (C == Euclidean) return range * range;
        else return range;
    }

    int build_into(const std::vector<int> &nids, std::vector<unsigned int> &pids, int l, int r) const {
        if (l >= r) return -1;
        const auto &p0 = points[pids[l]];
        node box{.min_x = p0.x, .max_x = p0.x, .min_y = p0.y, .max_y = p0.y};
        for (int i = l + 1; i < r; ++i) box.expand(points[pids[i]]);

        const bool sy = (static_cast<long double>(box.max_y) - static_cast<long double>(box.min_y)) >
                        (static_cast<long double>(box.max_x) - static_cast<long double>(box.min_x));
        const int mid = l + (r - l) / 2;
        auto key = [&](unsigned int i) { return sy ? std::pair(points[i].y, points[i].x) : std::pair(points[i].x, points[i].y); };
        std::nth_element(pids.begin() + l, pids.begin() + mid, pids.begin() + r, [&](unsigned int a, unsigned int b) { return key(a) < key(b); });

        const int u = nids[mid];
        node &nd = nodes[u];
        nd = box;
        nd.point_id = pids[mid];
        nd.size = r - l;
        nd.split_y = sy;
        nd.left = build_into(nids, pids, l, mid);
        nd.right = build_into(nids, pids, mid + 1, r);
        return u;
    }

    void collect_subtree(int u, std::vector<int> &nids, std::vector<unsigned int> &pids) const {
        if (u == -1) return;
        nids.push_back(u);
        pids.push_back(nodes[u].point_id);
        collect_subtree(nodes[u].left, nids, pids);
        collect_subtree(nodes[u].right, nids, pids);
    }

    int rebuild_subtree(int u) const {
        const int n = nodes[u].size;
        std::vector<int> nids;
        std::vector<unsigned int> pids;
        nids.reserve(std::size_t(n));
        pids.reserve(std::size_t(n));
        collect_subtree(u, nids, pids);
        return build_into(nids, pids, 0, n);
    }

    void insert_one(unsigned int pid) const {
        const vec2<T> &p = points[pid];
        const int nid = static_cast<int>(nodes.size());
        nodes.push_back({pid, -1, -1, 1, false, p.x, p.x, p.y, p.y});
        if (root == -1) {
            root = nid;
            return;
        }

        std::vector<std::pair<int, bool>> path;
        for (int cur = root;;) {
            node &nd = nodes[cur];
            ++nd.size;
            nd.expand(p);
            const auto &cp = points[nd.point_id];
            const bool right = nd.split_y ? (p.y >= cp.y) : (p.x >= cp.x);
            path.emplace_back(cur, right);
            int &ch = right ? nd.right : nd.left;
            if (ch == -1) {
                nodes[nid].split_y = !nd.split_y;
                ch = nid;
                break;
            }
            cur = ch;
        }
        for (std::size_t i = 0; i < path.size(); ++i) {
            const int u = path[i].first, n = nodes[u].size;
            if (n >= 8 && std::max(sz(nodes[u].left), sz(nodes[u].right)) * 4 > n * 3) {
                const int nr = rebuild_subtree(u);
                if (i == 0) root = nr;
                else (path[i - 1].second ? nodes[path[i - 1].first].right : nodes[path[i - 1].first].left) = nr;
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
        for (unsigned int pid: pending) insert_one(pid);
        pending.clear();
    }

    template<DistanceAlgo C, Arithmetic D>
    D calc_bbox_distance(const vec2<T> &p, const node &nd) const {
        const D dx = std::abs(static_cast<D>(p.x) - std::clamp < D > (p.x, nd.min_x, nd.max_x));
        const D dy = std::abs(static_cast<D>(p.y) - std::clamp < D > (p.y, nd.min_y, nd.max_y));
        return combine_dist<C>(dx, dy);
    }

    template<DistanceAlgo C, Arithmetic D>
    bool is_bbox_inside(const vec2<T> &p, const node &nd, D range, D limit) const {
        const D dx = std::max(std::abs(static_cast<D>(p.x) - static_cast<D>(nd.min_x)), std::abs(static_cast<D>(p.x) - static_cast<D>(nd.max_x)));
        const D dy = std::max(std::abs(static_cast<D>(p.y) - static_cast<D>(nd.min_y)), std::abs(static_cast<D>(p.y) - static_cast<D>(nd.max_y)));
        return dx <= range && dy <= range && combine_dist<C>(dx, dy) <= limit;
    }

    void collect_all(int u, std::vector<unsigned int> &res) const {
        if (u == -1) return;
        res.push_back(nodes[u].point_id);
        collect_all(nodes[u].left, res);
        collect_all(nodes[u].right, res);
    }

    template<DistanceAlgo C, Arithmetic D>
    void search_range(int u, const vec2<T> &p, D range, D limit, std::vector<unsigned int> &res) const {
        if (u == -1) return;
        const node &nd = nodes[u];
        if (calc_bbox_distance<C, D>(p, nd) > limit) return;
        if (is_bbox_inside<C, D>(p, nd, range, limit)) {
            collect_all(u, res);
            return;
        }
        if (calc_vec_distance < C, T, D > (p, points[nd.point_id]) <= limit) res.push_back(nd.point_id);
        search_range<C, D>(nd.left, p, range, limit, res);
        search_range<C, D>(nd.right, p, range, limit, res);
    }

    template<DistanceAlgo C, Arithmetic D, bool Ties, bool HasLimit, class Visit>
    void search_nearest_dfs(int u, const vec2<T> &p, D limit, D &best, bool &found, Visit &visit) const {
        if (u == -1) return;
        const node &nd = nodes[u];
        const D d = calc_vec_distance < C, T, D>(p, points[nd.point_id]);
        if (!HasLimit || d <= limit) {
            if (!found || d < best) {
                best = d;
                found = true;
                visit(nd.point_id, true);
            } else if constexpr (Ties) { if (d == best) visit(nd.point_id, false); }
        }
        int c1 = nd.left, c2 = nd.right;
        D d1 = c1 != -1 ? calc_bbox_distance<C, D>(p, nodes[c1]) : std::numeric_limits < D > ::max();
        D d2 = c2 != -1 ? calc_bbox_distance<C, D>(p, nodes[c2]) : std::numeric_limits < D > ::max();
        if (d2 < d1) {
            std::swap(c1, c2);
            std::swap(d1, d2);
        }
        auto go = [&](int ch, D dc) {
            if (ch == -1 || (HasLimit && dc > limit)) return;
            if (!found || (Ties ? dc <= best : dc < best)) search_nearest_dfs<C, D, Ties, HasLimit>(ch, p, limit, best, found, visit);
        };
        go(c1, d1);
        go(c2, d2);
    }

    template<DistanceAlgo C, bool Ties, bool HasLimit, Arithmetic R = T>
    auto nearest_impl(const vec2<T> &p, R range = 0) const {
        using D = dist_t<R>;
        using Ret = std::conditional_t<Ties, std::vector<unsigned int>, std::optional<unsigned int>>;
        if (points.empty()) return Ret{};
        if constexpr (HasLimit) { if (range < 0) return Ret{}; }
        ensure_built();
        const D limit = HasLimit ? to_limit<C>(static_cast<D>(range)) : std::numeric_limits<D>::max();
        D best = limit;
        bool found = false;
        if constexpr (Ties) {
            std::vector<unsigned int> res;
            auto on = [&](unsigned int id, bool nw) {
                if (nw) res.clear();
                res.push_back(id);
            };
            if (!HasLimit || calc_bbox_distance<C, D>(p, nodes[root]) <= limit) search_nearest_dfs<C, D, true, HasLimit>(root, p, limit, best, found, on);
            return res;
        } else {
            unsigned int res = 0;
            auto on = [&](unsigned int id, bool) { res = id; };
            if (!HasLimit || calc_bbox_distance<C, D>(p, nodes[root]) <= limit) search_nearest_dfs<C, D, false, HasLimit>(root, p, limit, best, found, on);
            return found ? std::optional<unsigned int>(res) : std::nullopt;
        }
    }

public:
    kd_tree() = default;
    [[nodiscard]] std::size_t size() const { return points.size(); }
    [[nodiscard]] bool empty() const { return points.empty(); }
    [[nodiscard]] const vec2<T> &get_point(unsigned int i) const { return points.at(i); }

    unsigned int add_point(const vec2<T> &v) {
        const auto id = static_cast<unsigned int>(points.size());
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
        const auto sz = static_cast<std::size_t>(n);
        nodes.resize(sz);
        std::vector<int> nids(sz);
        std::vector<unsigned int> pids(sz);
        std::iota(nids.begin(), nids.end(), 0);
        std::iota(pids.begin(), pids.end(), 0u);
        root = build_into(nids, pids, 0, n);
    }

    template<DistanceAlgo C, Arithmetic R>
    std::vector<unsigned int> query_range(const vec2<T> &pos, R range) const {
        std::vector<unsigned int> res;
        if (points.empty() || range < 0) return res;
        ensure_built();
        using D = dist_t<R>;
        const D dr = static_cast<D>(range);
        search_range<C, D>(root, pos, dr, to_limit<C>(dr), res);
        return res;
    }

    template<DistanceAlgo C, Arithmetic R>
    std::vector<unsigned int> query_range_nearest(const vec2<T> &pos, R range) const { return nearest_impl<C, true, true>(pos, range); }

    template<DistanceAlgo C, Arithmetic R>
    std::optional<unsigned int> get_range_nearest(const vec2<T> &pos, R range) const { return nearest_impl<C, false, true>(pos, range); }

    template<DistanceAlgo C>
    std::vector<unsigned int> query_nearest(const vec2<T> &pos) const { return nearest_impl<C, true, false>(pos); }

    template<DistanceAlgo C>
    std::optional<unsigned int> get_nearest(const vec2<T> &pos) const { return nearest_impl<C, false, false>(pos); }
};
