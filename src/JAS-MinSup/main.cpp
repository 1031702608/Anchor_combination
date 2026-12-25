// JAS-MinSup: peeling-path ablation dropping multi-root grouping and BFS distance d_R (JAS_PATH_MODE_MINSUP).
#include "common/Run.h"
#include "JAS-Init/Initialize.h"
#include "JAS/Exchange.h"

int main(int argc, char **argv) {
    using jas::exchange::Mode;
    return cli::run(argc, argv, jas::initialize, jas::exchange::exchange<Mode::Full>);
}
