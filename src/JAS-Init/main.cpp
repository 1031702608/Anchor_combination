#include "common/Run.h"
#include "JAS-Init/Initialize.h"

int main(int argc, char **argv) {
    return cli::run(argc, argv, jas::initialize);
}
