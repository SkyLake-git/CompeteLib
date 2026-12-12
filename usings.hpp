#include <gmpxx.h>
#include <ext/pb_ds/assoc_container.hpp>
#include <ext/pb_ds/tree_policy.hpp>

using ll = long long;
using ull = unsigned long long;
using ld = long double;
#ifdef COMPETE_ATCODER
using bigint = mpz_class;
using bigfloat = mpf_class;
using frac = mpq_class;
template<typename T, typename C>
using ordered_set = __gnu_pbds::tree<
    T,
    __gnu_pbds::null_type,
    C,
    __gnu_pbds::rb_tree_tag,
    __gnu_pbds::tree_order_statistics_node_update
>;
#endif
using namespace std;
