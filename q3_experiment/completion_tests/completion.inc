#include "xscugic.h"
#include "xil_exception.h"

/* SDT reports an SPI offset. GIC interrupt IDs start at 32 for SPIs. */
#define MLP_IRQ (32U + XPAR_FABRIC_MLP_TOP_0_INTR)
static XScuGic gic;
static volatile unsigned irq_count;
static volatile unsigned done;
static u32 status_reads;
static void completed(void *arg) {
    (void)arg;
    if (Xil_In32(BASE + 0x0c) & 1U) {
        Xil_Out32(BASE + 0x0c, 1U);
        irq_count++;
        done = 1;
        asm volatile("dsb sy\nsev" ::: "memory");
    }
}
static int initialize_completion(void) {
#if POLICY == 2
    XScuGic_Config *cfg = XScuGic_LookupConfig(XPAR_XSCUGIC_0_BASEADDR);
    if (!cfg || XScuGic_CfgInitialize(&gic, cfg, cfg->CpuBaseAddress) != XST_SUCCESS)
        return 1;
    if (XScuGic_Connect(&gic, MLP_IRQ, completed, NULL) != XST_SUCCESS) return 1;
    XScuGic_SetPriorityTriggerType(&gic, MLP_IRQ, 0xa0, 1);
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT,
        (Xil_ExceptionHandler)XScuGic_InterruptHandler, &gic);
    XScuGic_Enable(&gic, MLP_IRQ);
    Xil_ExceptionEnable();
    Xil_Out32(BASE + 0x08, 1);
    Xil_Out32(BASE + 0x04, 1);
#endif
    return 0;
}
static void run(void) {
    unsigned reads = 0;
    done = 0;
    Xil_Out32(BASE, 1);
#if POLICY == 2
    /* SEV in the ISR covers completion between the flag check and WFE. */
    while (!done) asm volatile("wfe" ::: "memory");
#else
    for (;;) {
        reads++;
        if (Xil_In32(BASE) & 2) break;
#if POLICY == 1
        /* 256 decrement/branch iterations between unsuccessful MMIO reads. */
        unsigned n = 256;
        asm volatile("1: subs %0,%0,#1\nbne 1b" : "+r"(n) :: "cc");
#endif
    }
#endif
    status_reads += reads;
}
