// JAS-NoBnB: disables Lemma 4 branch-and-bound pruning in Algorithm 6 (JAS_DISABLE_BNB).
#include "common/Run.h"
#include "JAS-Init/Initialize.h"
#include "JAS/Exchange.h"

int main(int argc, char **argv) {
    using jas::exchange::Mode;
    return cli::run(argc, argv, jas::initialize, jas::exchange::exchange<Mode::Full>);
}
