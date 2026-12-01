#include "board.h"

/*
 * Interrupt handler prototypes must be visible in the file that contains
 * main(), otherwise SDCC does not place them in the vector table.
 */

void main(void)
{
    board_init_safe();
    clock_init();

    for (;;) {
        /* Main loop. */
    }
}
