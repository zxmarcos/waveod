/* Simulator: platform identity and virtual time. */
#include "host/host.h"
#include "platform/clocks.h"
#include "platform/cpu.h"
#include "platform/platform.h"
#include "platform/time.h"


void plat_init(void) {}
const char *plat_name(void) { return "simulator"; }
uint32_t plat_core_hz(void) { return 0; }
uint32_t plat_boot_core_hz(void) { return 0; }
uint32_t plat_set_core_mhz(uint32_t mhz, void (*running)(uint32_t hz)) { return 0; }
int plat_cpu_temp(void) { return PLAT_TEMP_NONE; }
int plat_temp_panic(int tenths) { (void)tenths; return 0; }

/* no clock tree on the PC */
int plat_clock_regs(uint32_t *addr, uint32_t *boot, uint32_t *now, int max) { return 0; }
void plat_clock_tree(int boot, struct clock_tree *out) { *out = (struct clock_tree){ 0 }; }
void plat_clock_diag(char *out, unsigned size)
{
    if (size)
        out[0] = 0;
}

int host_bootloader_requests, host_restarts;

void plat_restart(uint32_t delay_ms)
{
    (void)delay_ms;
    host_restarts++;
}

void plat_enter_bootloader(uint32_t delay_ms)
{
    (void)delay_ms;
    host_bootloader_requests++;
}


static uint32_t now_ms;

uint32_t time_ms(void) { return now_ms; }
static void (*tick_hook)(uint32_t ms);
void time_set_tick_hook(void (*fn)(uint32_t ms)) { tick_hook = fn; }
void (*host_on_delay)(uint32_t ms);       /* main_host.c: the audio of that time runs, as the interrupt would */
void time_delay_ms(uint32_t ms)
{
    if (host_on_delay)
        host_on_delay(ms);
    else
        now_ms += ms;
}
void time_delay_us(uint32_t us) { (void)us; }
uint32_t time_cycles(void) { return 0; }
void host_time_advance(uint32_t ms)
{
    while (ms--) {
        now_ms++;
        if (tick_hook)
            tick_hook(now_ms);
    }
}

uint32_t cpu_irq_disable(void) { return 0; }
void cpu_irq_restore(uint32_t state) { (void)state; }
void cpu_dcache_flush(void) {}
void cpu_code_written(const void *p, uint32_t n) { (void)p; (void)n; }
