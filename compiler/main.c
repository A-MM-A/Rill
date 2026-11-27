/*
 * Rill compiler entry point.
 * All the work happens in cli/ (reading the command) and driver/ (running the stages).
 */
#include "cli/cli.h"

int main(int argc, char **argv)
{
    return cli_run(argc, argv);
}
