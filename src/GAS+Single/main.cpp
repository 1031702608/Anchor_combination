#include "common/Run.h"
#include "GAS/GAS.h"
#include "JAS/Exchange.h"

int main(int argc, char **argv) {
    using jas::exchange::Mode;
    return cli::run(argc, argv, gas::select, jas::exchange::exchange<Mode::Single>);
}
