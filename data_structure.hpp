#pragma once
#include <algorithm>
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
