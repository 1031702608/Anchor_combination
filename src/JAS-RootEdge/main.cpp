// JAS-RootEdge: peeling-path ablation omitting root grouping (treating each initially deficient edge as an individual root) while keeping BFS distance d_R (JAS_ROOT_SINGLETON).
#include "common/Run.h"
#include "JAS-Init/Initialize.h"
#include "JAS/Exchange.h"

int main(int argc, char **argv) {
    using jas::exchange::Mode;
    return cli::run(argc, argv, jas::initialize, jas::exchange::exchange<Mode::Full>);
}
