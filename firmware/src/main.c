#include "app.h"
#include "isr.h"    /* SDCC builds the vector table from the ISR prototypes here */

void main(void)
{
    app_init();
    for (;;) {
        app_poll();
    }
}
