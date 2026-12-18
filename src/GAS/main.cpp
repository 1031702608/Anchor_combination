#include "common/Run.h"
#include "GAS/GAS.h"

int main(int argc, char **argv) {
    return cli::run(argc, argv, gas::select);
}
