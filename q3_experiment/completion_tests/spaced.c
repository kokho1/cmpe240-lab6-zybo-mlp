#include <stdio.h>
#include "xil_io.h"
#include "xil_cache.h"
#include "xparameters.h"
#include "xiltimer.h"
#include "test_data.h"

#define THRESHOLD 128
#define NUM_WORDS 25
#define BASE 0x43c00000U
#define GTIMER_CTRL 0xf8f00208U
static u32 image_ddr[32] __attribute__((aligned(64)));
#if OPT_PACK
__attribute__((optimize("O2"),noinline))
#endif
#include "pack.inc"

static void flush(void) {
#if !LITE
    Xil_DCacheFlushRange((UINTPTR)image_ddr, sizeof(image_ddr));
#endif
}
static void setup(void) {
#if LITE
    for (int w = 0; w < NUM_WORDS; w++)
        Xil_Out32(BASE + 0x80 + 4*w, image_ddr[w]);
#else
    Xil_Out32(BASE + 0x10, (UINTPTR)image_ddr);
    Xil_Out32(BASE + 0x14, 0);
#endif
}
#include "completion.inc"
static u32 result(void) {
    return Xil_In32(BASE + (LITE ? 0x10 : 0x1c));
}
static unsigned predictions[N_IMG];
static int score(void) {
    unsigned correct = 0, mismatch = 0;
    for (int i = 0; i < N_IMG; i++) {
        correct += predictions[i] == test_label[i];
        mismatch += predictions[i] != golden_pred[i];
    }
    printf("images=%d correct=%u golden_mismatches=%u\r\n", N_IMG, correct, mismatch);
    return mismatch != 0;
}
static inline u32 cycles(void) {
    u32 value;
    asm volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(value));
    return value;
}
int main(void) {
    XTime a, b, t[6];
    u64 ticks[5] = {0};
    Xil_Out32(GTIMER_CTRL, 1);
    asm volatile("mcr p15, 0, %0, c9, c12, 0" :: "r"(5U));
    asm volatile("mcr p15, 0, %0, c9, c12, 1" :: "r"(1U << 31));
    u32 c0 = cycles();
    XTime_GetTime(&a);
    for (volatile int k = 0; k < 2000000; k++) {}
    XTime_GetTime(&b);
    u32 delta = cycles() - c0;
    if (b == a || delta == 0) { puts("Timer calibration failed"); return 1; }
    double ratio = (double)delta / (b-a);
    double hz = XPAR_CPU_CORE_CLOCK_FREQ_HZ / ratio;
    printf("\r\nMLP1 %s timer_Hz=%.1f cpu_ticks_per_timer_tick=%.3f FCLK0_CTRL=%08lx\r\n",
           LITE ? "lite" : OPT_PACK ? "after" : "before", hz, ratio, (unsigned long)Xil_In32(0xf8000170));
    if (!(Xil_In32(BASE) & 4)) { puts("IP busy"); return 1; }
    printf("policy=%d (0=continuous,1=spaced,2=interrupt) cache_flush=1\r\n", POLICY);
    if (initialize_completion()) {puts("IRQ setup failed");return 1;}
    for (int i = 0; i < N_IMG; i++) {
        XTime_GetTime(t); prepare_image(i);
        XTime_GetTime(t+1); flush();
        XTime_GetTime(t+2); setup();
        XTime_GetTime(t+3); run();
        XTime_GetTime(t+4); predictions[i] = result();
        XTime_GetTime(t+5);
        for (int k = 0; k < 5; k++) ticks[k] += t[k+1] - t[k];
    }
    const char *names[] = {"pack", "flush", "setup", "start_to_done", "read"};
    for (int k = 0; k < 5; k++)
        printf("%s_us=%.3f ", names[k], ticks[k] * 1e6 / (hz * N_IMG));
    puts("");
    int failed = score();
    status_reads = 0; irq_count = 0;
    XTime_GetTime(&a);
    for (int i = 0; i < N_IMG; i++) {
        prepare_image(i); flush(); setup(); run(); predictions[i] = result();
    }
    XTime_GetTime(&b);
    printf("batch_ticks=%llu elapsed_s=%.6f total_us_per_image=%.3f images/s=%.2f\r\n",
           (unsigned long long)(b-a), (b-a)/hz, (b-a)*1e6/(hz*N_IMG), N_IMG*hz/(b-a));
    printf("batch_status_reads=%u reads_per_image=%.3f done_interrupts=%u\r\n", status_reads,(double)status_reads/N_IMG,irq_count);
    failed |= score();
    puts("DONE");
    return failed;
}
