// JAS-NoUB: disables Lemma 6 fast fractional-share upper bound in Algorithm 7 (JAS_DISABLE_UB).
#include "common/Run.h"
#include "JAS-Init/Initialize.h"
#include "JAS/Exchange.h"

int main(int argc, char **argv) {
    using jas::exchange::Mode;
    return cli::run(argc, argv, jas::initialize, jas::exchange::exchange<Mode::Full>);
}
