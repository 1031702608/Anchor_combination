// JAS-NoAll: disables both Lemma 4 (JAS_DISABLE_BNB) and Lemma 6 (JAS_DISABLE_UB).
#include "common/Run.h"
#include "JAS-Init/Initialize.h"
#include "JAS/Exchange.h"

int main(int argc, char **argv) {
    using jas::exchange::Mode;
    return cli::run(argc, argv, jas::initialize, jas::exchange::exchange<Mode::Full>);
}
