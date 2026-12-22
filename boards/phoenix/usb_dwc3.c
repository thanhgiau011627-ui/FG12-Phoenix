#include "usb_dwc3.h"
#include "hal/arch.h"
#include "hal/mmio.h"
#include "platform.h"

/* -------------------------------------------------------------------------
 * Synopsys DWC3 register map (offsets from PLAT_DWC3_BASE = 0x0a600000)
 * ------------------------------------------------------------------------- */
#define DWC3_GCTL           0xc110UL
#define DWC3_GSTS           0xc118UL
#define DWC3_GSNPSID        0xc120UL
#define DWC3_GUSB2PHYCFG0   0xc200UL
#define DWC3_GUSB3PIPECTL0  0xc2c0UL

#define DWC3_GEVNTADRLO0    0xc400UL
#define DWC3_GEVNTADRHI0    0xc404UL
#define DWC3_GEVNTSIZ0      0xc408UL
#define DWC3_GEVNTCOUNT0    0xc40cUL

#define DWC3_DCFG           0xc700UL
#define DWC3_DCTL           0xc704UL
#define DWC3_DEVTEN         0xc708UL
#define DWC3_DSTS           0xc70cUL
#define DWC3_DALEPENA       0xc720UL

#define DWC3_DEPCMDPAR2(n)  (0xc800UL + (uintptr_t)(n) * 0x10UL)
#define DWC3_DEPCMDPAR1(n)  (0xc804UL + (uintptr_t)(n) * 0x10UL)
#define DWC3_DEPCMDPAR0(n)  (0xc808UL + (uintptr_t)(n) * 0x10UL)
#define DWC3_DEPCMD(n)      (0xc80cUL + (uintptr_t)(n) * 0x10UL)

/* Qualcomm QSCRATCH wrapper registers (offset from PLAT_USB3_BASE). */
#define QSCRATCH_HS_PHY_CTRL    0xf8810UL
#define QSCRATCH_UTMI_VBUS_VLD  (1U << 20)
#define QSCRATCH_SW_SESSVLD_SEL (1U << 28)

/* DSTS */
#define DSTS_DEVCTRLHLT         (1U << 22)

/* QCOM GDSCR bits (usb30_prim_gdsc @ 0x0010f004) */
#define GDSCR_SW_COLLAPSE   (1U << 0)
#define GDSCR_PWR_ON        (1U << 31)

/* QUSB2 v2 HS PHY power-control register (offset from PLAT_QUSB2_PHY_BASE,
 * mainline Linux drivers/phy/qualcomm/phy-qcom-qusb2.c). */
#define QUSB2PHY_PORT_PWR_CTRL1     0x210UL
#define QUSB2PHY_PWR_CTRL1_PWR_DOWN (1U << 0)
#define QUSB2PHY_PWR_CTRL1_CLAMP_N  (1U << 5)

/* SM7150 GCC USB3 branch clock registers (offsets from PLAT_GCC_BASE = 0x100000,
 * from mainline Linux drivers/clk/qcom/gcc-sm7150.c). */
#define GCC_CFG_NOC_USB3_PRIM_AXI_CBCR  0x0502cUL
#define GCC_USB30_PRIM_MASTER_CBCR      0x0f010UL
#define GCC_USB30_PRIM_MOCK_UTMI_CBCR   0x0f018UL
#define GCC_USB3_PRIM_PHY_AUX_CBCR      0x0f050UL
#define GCC_USB_PHY_CFG_AHB2PHY_CBCR    0x6a004UL
#define GCC_AGGRE_USB3_PRIM_AXI_CBCR    0x8201cUL
#define CBCR_CLK_ENABLE                 (1U << 0)
#define CBCR_CLK_OFF                    (1U << 31)

/* GSNPSID */
#define DWC3_ID_MASK        0xffff0000U
#define DWC3_ID_MAGIC       0x55330000U

/* GCTL */
#define GCTL_DSBLCLKGTNG    (1U << 0)
#define GCTL_CORESOFTRESET  (1U << 11)
#define GCTL_PRTCAP_MASK    (3U << 12)
#define GCTL_PRTCAP_DEVICE  (2U << 12)

/* GUSB2PHYCFG0 */
#define GUSB2PHYCFG_PHYIF       (1U << 3)
#define GUSB2PHYCFG_SUSPHY      (1U << 6)
#define GUSB2PHYCFG_ENBLSLPM    (1U << 8)
#define GUSB2PHYCFG_TRDTIM_MASK (0xfU << 10)
#define GUSB2PHYCFG_TRDTIM_8BIT (0x9U << 10)
#define GUSB2PHYCFG_PHYSOFTRST  (1U << 31)

/* GUSB3PIPECTL0 */
#define GUSB3PIPECTL_SUSPHY     (1U << 17)
#define GUSB3PIPECTL_PHYSOFTRST (1U << 31)

/* GEVNTSIZ */
#define GEVNTSIZ_INTMASK    (1U << 31)

/* DCFG */
#define DCFG_SPEED_MASK     0x7U
#define DCFG_SPEED_HS       0x0U
#define DCFG_DEVADDR_SHIFT  3
#define DCFG_DEVADDR_MASK   (0x7fU << DCFG_DEVADDR_SHIFT)
#define DCFG_NUMP_SHIFT     17
#define DCFG_NUMP_MASK      (0x1fU << DCFG_NUMP_SHIFT)

/* DCTL */
#define DCTL_CSFTRST        (1U << 30)
#define DCTL_RUN_STOP       (1U << 31)

/* DEVTEN */
#define DEVTEN_DISCONN      (1U << 0)
#define DEVTEN_USBRST       (1U << 1)
#define DEVTEN_CONNECTDONE  (1U << 2)

/* DEPCMD */
#define DEPCMD_SETEPCONFIG      1U
#define DEPCMD_SETTRANSFRES     2U
#define DEPCMD_GETEPSTATE       3U
#define DEPCMD_SETSTALL         4U
#define DEPCMD_CLEARSTALL       5U
#define DEPCMD_STARTXFER        6U
#define DEPCMD_UPDATEXFER       7U
#define DEPCMD_ENDXFER          8U
#define DEPCMD_STARTCFG         9U
#define DEPCMD_CMDACT           (1U << 10)
#define DEPCMD_PARAM_SHIFT      16
#define DEPCMD_STATUS_MASK      (0xfU << 12)

/* DEPCFG PAR0 */
#define DEPCFG_EP_TYPE_CTRL     0U
#define DEPCFG_EP_TYPE_ISOC     1U
#define DEPCFG_EP_TYPE_BULK     2U
#define DEPCFG_EP_TYPE_INT      3U
#define DEPCFG_EP_TYPE_SHIFT    1
#define DEPCFG_MPS_SHIFT        3
#define DEPCFG_FIFO_NUM_SHIFT   17
#define DEPCFG_ACTION_INIT      (0U << 30)
#define DEPCFG_ACTION_MODIFY    (2U << 30)

/* DEPCFG PAR1 */
#define DEPCFG_XFER_COMPLETE_EN (1U << 8)
#define DEPCFG_XFER_NRDY_EN     (1U << 10)
#define DEPCFG_EP_NUM_SHIFT     25

/* Physical endpoint numbers */
#define PEP_EP0_OUT     0U
#define PEP_EP0_IN      1U
#define PEP_BULK_OUT    2U  /* EP1 OUT (0x01) */
#define PEP_BULK_IN     3U  /* EP1 IN  (0x81) */
#define PEP_INT_IN      5U  /* EP2 IN  (0x82) */

/* Endpoint max packet sizes (High-Speed) */
#define EP0_MPS         64U
#define BULK_MPS        512U
#define INT_MPS         16U

/* TRB control flags */
#define TRB_HWO         (1U << 0)
#define TRB_LST         (1U << 1)
#define TRB_IOC         (1U << 11)
#define TRB_CTL_SHIFT   4
#define TRB_CTL_NORMAL  (1U << TRB_CTL_SHIFT)
#define TRB_CTL_SETUP   (2U << TRB_CTL_SHIFT)
#define TRB_CTL_STAT2   (3U << TRB_CTL_SHIFT)
#define TRB_CTL_STAT3   (4U << TRB_CTL_SHIFT)
#define TRB_CTL_DATA    (5U << TRB_CTL_SHIFT)

/* Event types */
#define DEPEVT_XFERCOMPLETE     1U
#define DEPEVT_XFERINPROGRESS   2U
#define DEPEVT_XFERNOTREADY     3U
#define DEPEVT_STATUS_DATA      1U
#define DEPEVT_STATUS_STATUS    2U

#define DEVT_DISCONNECT         0U
#define DEVT_USBRST             1U
#define DEVT_CONNECTDONE        2U

/* USB standard / CDC requests */
#define USB_REQ_DIR_IN          0x80U
#define USB_REQ_TYPE_MASK       0x60U
#define USB_REQ_TYPE_STD        0x00U
#define USB_REQ_TYPE_CLASS      0x20U

#define USB_REQ_GET_STATUS          0x00U
#define USB_REQ_CLEAR_FEATURE       0x01U
#define USB_REQ_SET_ADDRESS         0x05U
#define USB_REQ_GET_DESCRIPTOR      0x06U
#define USB_REQ_GET_CONFIGURATION   0x08U
#define USB_REQ_SET_CONFIGURATION   0x09U
#define USB_REQ_GET_INTERFACE       0x0aU
#define USB_REQ_SET_INTERFACE       0x0bU

#define USB_DESC_DEVICE         0x01U
#define USB_DESC_CONFIG         0x02U
#define USB_DESC_STRING         0x03U
#define USB_DESC_DEV_QUAL       0x06U

#define CDC_SET_LINE_CODING         0x20U
#define CDC_GET_LINE_CODING         0x21U
#define CDC_SET_CONTROL_LINE_STATE  0x22U

/* -------------------------------------------------------------------------
 * DMA structures (non-cacheable RAM while MMU/D-cache are off)
 * ------------------------------------------------------------------------- */
struct dwc3_trb {
    uint32_t bpl;
    uint32_t bph;
    uint32_t size;
    uint32_t ctrl;
} __attribute__((aligned(16)));

struct usb_setup_pkt {
    uint8_t  bmRequestType;
    uint8_t  bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} __attribute__((packed));

#define EVBUF_SIZE      4096U
#define EVBUF_WORDS     (EVBUF_SIZE / 4U)
#define EP0_BUF_SIZE    512U
#define TX_RING_SIZE    4096U   /* power of 2 */
#define RX_RING_SIZE    512U    /* power of 2 */
#define BULK_BUF_SIZE   512U

static uint32_t g_evbuf[EVBUF_WORDS] __attribute__((aligned(4096)));
static uint32_t g_ev_idx;

static struct dwc3_trb g_ep0_out_trb   __attribute__((aligned(16)));
static struct dwc3_trb g_ep0_in_trb    __attribute__((aligned(16)));
static struct dwc3_trb g_bulk_out_trb  __attribute__((aligned(16)));
static struct dwc3_trb g_bulk_in_trb   __attribute__((aligned(16)));

static uint8_t g_ep0_setup[8]           __attribute__((aligned(64)));
static uint8_t g_ep0_buf[EP0_BUF_SIZE]  __attribute__((aligned(64)));
static uint8_t g_bulk_out_buf[BULK_BUF_SIZE] __attribute__((aligned(64)));
static uint8_t g_bulk_in_buf[BULK_BUF_SIZE]  __attribute__((aligned(64)));

/* Console ring buffers (TX can be filled before USB is initialized). */
static char     g_tx_ring[TX_RING_SIZE];
static uint32_t g_tx_head;
static uint32_t g_tx_tail;

static char     g_rx_ring[RX_RING_SIZE];
static uint32_t g_rx_head;
static uint32_t g_rx_tail;

/* Controller / gadget state */
static int      g_inited;
static int      g_init_status = USB_DWC3_ST_UNINIT;
static uint32_t g_event_count;
static uint32_t g_seen_flags;
static int      g_ep0_out_active;
static int      g_ep0_in_active;
static int      g_ep0_want_status_in;
static int      g_ep0_want_status_out;
static int      g_ep0_want_status_3stage;
static int      g_configured;
static int      g_dtr;
static int      g_ep0_state;
#define EP0_ST_SETUP        0
#define EP0_ST_DATA_IN      1
#define EP0_ST_DATA_OUT     2
#define EP0_ST_STATUS_IN    3
#define EP0_ST_STATUS_OUT   4

static int      g_pending_class_out;
static uint8_t  g_line_coding[7] = {
    0x00, 0xc2, 0x01, 0x00, /* 115200 baud LE */
    0x00,                   /* 1 stop bit     */
    0x00,                   /* no parity      */
    0x08                    /* 8 data bits    */
};

static uint32_t g_rsc_ep0_out, g_rsc_ep0_in;
static uint32_t g_rsc_bulk_out, g_rsc_bulk_in;
static int      g_bulk_in_busy;
static int      g_bulk_out_busy;
static uint32_t g_ep0_expect_out;

/* -------------------------------------------------------------------------
 * Minimal USB CDC-ACM descriptors (High-Speed 2.0)
 * ------------------------------------------------------------------------- */
static const uint8_t g_dev_desc[18] = {
    18,                 /* bLength            */
    USB_DESC_DEVICE,    /* bDescriptorType    */
    0x00, 0x02,         /* bcdUSB 2.00        */
    0x02,               /* bDeviceClass CDC   */
    0x02,               /* bDeviceSubClass    */
    0x00,               /* bDeviceProtocol    */
    EP0_MPS,            /* bMaxPacketSize0    */
    0x6b, 0x1d,         /* idVendor  0x1d6b   */
    0x04, 0x01,         /* idProduct 0x0104   */
    0x00, 0x01,         /* bcdDevice 1.00     */
    1,                  /* iManufacturer      */
    2,                  /* iProduct           */
    3,                  /* iSerialNumber      */
    1,                  /* bNumConfigurations */
};

static const uint8_t g_dev_qual[10] = {
    10, USB_DESC_DEV_QUAL, 0x00, 0x02, 0x02, 0x02, 0x00, EP0_MPS, 1, 0
};

static const uint8_t g_cfg_desc[67] = {
    /* Configuration descriptor (9) */
    9, USB_DESC_CONFIG, 67, 0, 2, 1, 0, 0xc0, 50,
    /* Interface 0: CDC Comm / ACM (9) */
    9, 0x04, 0, 0, 1, 0x02, 0x02, 0x01, 0,
    /* Header functional descriptor (5) */
    5, 0x24, 0x00, 0x10, 0x01,
    /* Call Management functional descriptor (5) */
    5, 0x24, 0x01, 0x00, 1,
    /* ACM functional descriptor (4) */
    4, 0x24, 0x02, 0x02,
    /* Union functional descriptor (5) */
    5, 0x24, 0x06, 0, 1,
    /* EP2 IN Interrupt (7) */
    7, 0x05, 0x82, 0x03, INT_MPS, 0, 16,
    /* Interface 1: CDC Data (9) */
    9, 0x04, 1, 0, 2, 0x0a, 0x00, 0x00, 0,
    /* EP1 OUT Bulk (7) */
    7, 0x05, 0x01, 0x02, (BULK_MPS & 0xff), (BULK_MPS >> 8), 0,
    /* EP1 IN Bulk (7) */
    7, 0x05, 0x81, 0x02, (BULK_MPS & 0xff), (BULK_MPS >> 8), 0,
};

static const uint8_t g_str0[] = { 4, USB_DESC_STRING, 0x09, 0x04 };
static const uint8_t g_str1[] = {
    12, USB_DESC_STRING, 'F',0,'G',0,'#',0,'1',0,'2',0
};
static const uint8_t g_str2[] = {
    32, USB_DESC_STRING,
    'P',0,'h',0,'o',0,'e',0,'n',0,'i',0,'x',0,' ',0,
    'C',0,'o',0,'n',0,'s',0,'o',0,'l',0,'e',0
};
static const uint8_t g_str3[] = {
    14, USB_DESC_STRING, '0',0,'0',0,'0',0,'0',0,'0',0,'1',0
};

/* -------------------------------------------------------------------------
 * Small MMIO / memory helpers (no libc)
 * ------------------------------------------------------------------------- */
static inline uint32_t dwc3_r(uintptr_t off)
{
    return mmio_read32(PLAT_DWC3_BASE + off);
}

static inline void dwc3_w(uintptr_t off, uint32_t val)
{
    mmio_write32(PLAT_DWC3_BASE + off, val);
}

static inline uint32_t addr_lo(const void *p)
{
    return (uint32_t)((uintptr_t)p & 0xffffffffUL);
}

static inline uint32_t addr_hi(const void *p)
{
    return (uint32_t)(((uint64_t)(uintptr_t)p) >> 32);
}

static void mem_copy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
}

static void mem_zero(void *dst, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    for (size_t i = 0; i < n; i++) {
        d[i] = 0;
    }
}

/* -------------------------------------------------------------------------
 * DEPCMD helpers
 * ------------------------------------------------------------------------- */
static uint32_t dwc3_ep_cmd(uint32_t pep, uint32_t cmd,
                            uint32_t p0, uint32_t p1, uint32_t p2)
{
    dwc3_w(DWC3_DEPCMDPAR2(pep), p2);
    dwc3_w(DWC3_DEPCMDPAR1(pep), p1);
    dwc3_w(DWC3_DEPCMDPAR0(pep), p0);
    arch_mb();
    dwc3_w(DWC3_DEPCMD(pep), cmd | DEPCMD_CMDACT);

    for (uint32_t i = 0; i < 200000U; i++) {
        uint32_t v = dwc3_r(DWC3_DEPCMD(pep));
        if ((v & DEPCMD_CMDACT) == 0U) {
            return v;
        }
        arch_cpu_relax();
    }
    return 0xf000U;
}

static void dwc3_ep_cfg(uint32_t pep, uint32_t type, uint32_t mps,
                        uint32_t usb_ep_num, uint32_t fifo_num, int modify)
{
    uint32_t p0 = (type << DEPCFG_EP_TYPE_SHIFT) |
                  (mps << DEPCFG_MPS_SHIFT) |
                  (fifo_num << DEPCFG_FIFO_NUM_SHIFT) |
                  (modify ? DEPCFG_ACTION_MODIFY : DEPCFG_ACTION_INIT);
    uint32_t p1 = DEPCFG_XFER_COMPLETE_EN |
                  DEPCFG_XFER_NRDY_EN |
                  (usb_ep_num << DEPCFG_EP_NUM_SHIFT);
    (void)dwc3_ep_cmd(pep, DEPCMD_SETEPCONFIG, p0, p1, 0U);
}

static void dwc3_ep_set_rsc(uint32_t pep)
{
    (void)dwc3_ep_cmd(pep, DEPCMD_SETTRANSFRES, 1U, 0U, 0U);
}

static uint32_t dwc3_ep_start_xfer(uint32_t pep, struct dwc3_trb *trb,
                                   const void *buf, uint32_t len, uint32_t ctl)
{
    trb->bpl  = addr_lo(buf);
    trb->bph  = addr_hi(buf);
    trb->size = len & 0x00ffffffU;
    trb->ctrl = ctl | TRB_HWO | TRB_LST | TRB_IOC;
    arch_mb();

    uint32_t r = dwc3_ep_cmd(pep, DEPCMD_STARTXFER,
                             addr_hi(trb), addr_lo(trb), 0U);
    return (r >> DEPCMD_PARAM_SHIFT) & 0x7fU;
}

static void dwc3_ep_stall(uint32_t pep)
{
    (void)dwc3_ep_cmd(pep, DEPCMD_SETSTALL, 0U, 0U, 0U);
}

/* -------------------------------------------------------------------------
 * EP0 setup / control transfer state machine
 * ------------------------------------------------------------------------- */
static void dwc3_ep_end_xfer(uint32_t pep, uint32_t rsc_idx)
{
    uint32_t cmd = DEPCMD_ENDXFER | (rsc_idx << DEPCMD_PARAM_SHIFT);
    (void)dwc3_ep_cmd(pep, cmd, 0U, 0U, 0U);
    arch_delay_us(200U);
}

static void ep0_start_setup(void)
{
    if (g_ep0_out_active) {
        dwc3_ep_end_xfer(PEP_EP0_OUT, g_rsc_ep0_out);
        g_ep0_out_active = 0;
    }
    mem_zero(g_ep0_setup, sizeof(g_ep0_setup));
    g_ep0_state = EP0_ST_SETUP;
    g_pending_class_out = 0;
    g_ep0_expect_out = 0;
    g_rsc_ep0_out = dwc3_ep_start_xfer(PEP_EP0_OUT, &g_ep0_out_trb,
                                       g_ep0_setup, 8U, TRB_CTL_SETUP);
    g_ep0_out_active = 1;
}

static void ep0_start_data_in(const void *data, uint32_t len)
{
    if (g_ep0_in_active) {
        dwc3_ep_end_xfer(PEP_EP0_IN, g_rsc_ep0_in);
        g_ep0_in_active = 0;
    }
    if (len > EP0_BUF_SIZE) {
        len = EP0_BUF_SIZE;
    }
    if (data && len > 0U) {
        mem_copy(g_ep0_buf, data, len);
    }
    g_ep0_state = EP0_ST_DATA_IN;
    g_rsc_ep0_in = dwc3_ep_start_xfer(PEP_EP0_IN, &g_ep0_in_trb,
                                      g_ep0_buf, len, TRB_CTL_DATA);
    g_ep0_in_active = 1;
}

static void ep0_start_data_out(uint32_t len)
{
    if (g_ep0_out_active) {
        dwc3_ep_end_xfer(PEP_EP0_OUT, g_rsc_ep0_out);
        g_ep0_out_active = 0;
    }
    if (len > EP0_BUF_SIZE) {
        len = EP0_BUF_SIZE;
    }
    g_ep0_expect_out = len;
    g_ep0_state = EP0_ST_DATA_OUT;
    /* DWC3 requires EP0 OUT TRB length to be a multiple of EP0_MPS (64 B). */
    uint32_t trb_len = (len + EP0_MPS - 1U) & ~(EP0_MPS - 1U);
    if (trb_len == 0U) {
        trb_len = EP0_MPS;
    }
    g_rsc_ep0_out = dwc3_ep_start_xfer(PEP_EP0_OUT, &g_ep0_out_trb,
                                       g_ep0_buf, trb_len, TRB_CTL_DATA);
    g_ep0_out_active = 1;
}

static void ep0_start_status(int in_dir, int three_stage)
{
    /* Per DWC3 databook, wait for XferNotReady(STATUS) before issuing the
     * control status TRB so the hardware state machine stays aligned. */
    g_ep0_want_status_in = in_dir ? 1 : 0;
    g_ep0_want_status_out = in_dir ? 0 : 1;
    g_ep0_want_status_3stage = three_stage ? 1 : 0;
    g_ep0_state = in_dir ? EP0_ST_STATUS_IN : EP0_ST_STATUS_OUT;
}

static void ep0_issue_status_trb(void)
{
    uint32_t ctl = g_ep0_want_status_3stage ? TRB_CTL_STAT3 : TRB_CTL_STAT2;
    if (g_ep0_want_status_in) {
        g_ep0_want_status_in = 0;
        if (g_ep0_in_active) {
            dwc3_ep_end_xfer(PEP_EP0_IN, g_rsc_ep0_in);
            g_ep0_in_active = 0;
        }
        g_rsc_ep0_in = dwc3_ep_start_xfer(PEP_EP0_IN, &g_ep0_in_trb,
                                          g_ep0_buf, 0U, ctl);
        g_ep0_in_active = 1;
    } else if (g_ep0_want_status_out) {
        g_ep0_want_status_out = 0;
        if (g_ep0_out_active) {
            dwc3_ep_end_xfer(PEP_EP0_OUT, g_rsc_ep0_out);
            g_ep0_out_active = 0;
        }
        g_rsc_ep0_out = dwc3_ep_start_xfer(PEP_EP0_OUT, &g_ep0_out_trb,
                                           g_ep0_buf, 0U, ctl);
        g_ep0_out_active = 1;
    }
}

static void bulk_arm_out(void)
{
    if (!g_configured || g_bulk_out_busy) {
        return;
    }
    g_bulk_out_busy = 1;
    g_rsc_bulk_out = dwc3_ep_start_xfer(PEP_BULK_OUT, &g_bulk_out_trb,
                                        g_bulk_out_buf, BULK_BUF_SIZE,
                                        TRB_CTL_NORMAL);
}

static void bulk_kick_in(void)
{
    if (!g_configured || !g_dtr || g_bulk_in_busy || g_tx_head == g_tx_tail) {
        return;
    }

    uint32_t n = 0U;
    while (n < BULK_BUF_SIZE && g_tx_head != g_tx_tail) {
        g_bulk_in_buf[n++] = (uint8_t)g_tx_ring[g_tx_tail];
        g_tx_tail = (g_tx_tail + 1U) & (TX_RING_SIZE - 1U);
    }
    g_bulk_in_busy = 1;
    g_rsc_bulk_in = dwc3_ep_start_xfer(PEP_BULK_IN, &g_bulk_in_trb,
                                       g_bulk_in_buf, n, TRB_CTL_NORMAL);
}

static void configure_data_eps(int enable)
{
    if (enable) {
        (void)dwc3_ep_cmd(PEP_EP0_OUT, DEPCMD_STARTCFG | (2U << DEPCMD_PARAM_SHIFT),
                          0U, 0U, 0U);
        dwc3_ep_cfg(PEP_BULK_OUT, DEPCFG_EP_TYPE_BULK, BULK_MPS, 2U, 0U, 0);
        dwc3_ep_cfg(PEP_BULK_IN,  DEPCFG_EP_TYPE_BULK, BULK_MPS, 3U, 1U, 0);
        dwc3_ep_cfg(PEP_INT_IN,   DEPCFG_EP_TYPE_INT,  INT_MPS,  5U, 2U, 0);
        dwc3_ep_set_rsc(PEP_BULK_OUT);
        dwc3_ep_set_rsc(PEP_BULK_IN);
        dwc3_ep_set_rsc(PEP_INT_IN);

        uint32_t ena = dwc3_r(DWC3_DALEPENA);
        ena |= (1U << PEP_BULK_OUT) | (1U << PEP_BULK_IN) | (1U << PEP_INT_IN);
        dwc3_w(DWC3_DALEPENA, ena);

        g_configured = 1;
        g_seen_flags |= (1U << 6);
        if (g_init_status < USB_DWC3_ST_CONFIGURED) {
            g_init_status = USB_DWC3_ST_CONFIGURED;
        }
        g_bulk_in_busy = 0;
        g_bulk_out_busy = 0;
        bulk_arm_out();
    } else {
        uint32_t ena = (1U << PEP_EP0_OUT) | (1U << PEP_EP0_IN);
        dwc3_w(DWC3_DALEPENA, ena);
        g_configured = 0;
        g_dtr = 0;
        g_bulk_in_busy = 0;
        g_bulk_out_busy = 0;
    }
}

static void handle_setup(void)
{
    struct usb_setup_pkt s;
    mem_copy(&s, g_ep0_setup, sizeof(s));

    uint8_t type = s.bmRequestType & USB_REQ_TYPE_MASK;
    uint8_t dir_in = s.bmRequestType & USB_REQ_DIR_IN;

    if (type == USB_REQ_TYPE_STD) {
        switch (s.bRequest) {
        case USB_REQ_GET_DESCRIPTOR: {
            uint8_t dt = (uint8_t)(s.wValue >> 8);
            uint8_t di = (uint8_t)(s.wValue & 0xffU);
            const uint8_t *p = (const uint8_t *)0;
            uint32_t plen = 0U;

            if (dt == USB_DESC_DEVICE) {
                p = g_dev_desc; plen = sizeof(g_dev_desc);
            } else if (dt == USB_DESC_CONFIG) {
                p = g_cfg_desc; plen = sizeof(g_cfg_desc);
            } else if (dt == USB_DESC_DEV_QUAL) {
                p = g_dev_qual; plen = sizeof(g_dev_qual);
            } else if (dt == USB_DESC_STRING) {
                if (di == 0U) { p = g_str0; plen = sizeof(g_str0); }
                else if (di == 1U) { p = g_str1; plen = sizeof(g_str1); }
                else if (di == 2U) { p = g_str2; plen = sizeof(g_str2); }
                else if (di == 3U) { p = g_str3; plen = sizeof(g_str3); }
            }

            if (!p) {
                dwc3_ep_stall(PEP_EP0_OUT);
                ep0_start_setup();
                return;
            }
            if (plen > s.wLength) {
                plen = s.wLength;
            }
            ep0_start_data_in(p, plen);
            return;
        }
        case USB_REQ_SET_ADDRESS: {
            uint32_t dcfg = dwc3_r(DWC3_DCFG);
            dcfg &= ~DCFG_DEVADDR_MASK;
            dcfg |= ((uint32_t)(s.wValue & 0x7fU) << DCFG_DEVADDR_SHIFT);
            dwc3_w(DWC3_DCFG, dcfg);
            ep0_start_status(1, 0);
            return;
        }
        case USB_REQ_SET_CONFIGURATION:
            configure_data_eps(s.wValue != 0U);
            ep0_start_status(1, 0);
            return;
        case USB_REQ_GET_CONFIGURATION: {
            uint8_t c = g_configured ? 1U : 0U;
            ep0_start_data_in(&c, s.wLength ? 1U : 0U);
            return;
        }
        case USB_REQ_GET_STATUS: {
            uint16_t st = 0U;
            ep0_start_data_in(&st, (s.wLength < 2U) ? s.wLength : 2U);
            return;
        }
        case USB_REQ_GET_INTERFACE: {
            uint8_t alt = 0U;
            ep0_start_data_in(&alt, s.wLength ? 1U : 0U);
            return;
        }
        case USB_REQ_SET_INTERFACE:
        case USB_REQ_CLEAR_FEATURE:
            ep0_start_status(1, 0);
            return;
        default:
            dwc3_ep_stall(PEP_EP0_OUT);
            ep0_start_setup();
            return;
        }
    }

    if (type == USB_REQ_TYPE_CLASS) {
        if (s.bRequest == CDC_SET_LINE_CODING && !dir_in && s.wLength == 7U) {
            g_pending_class_out = 1;
            ep0_start_data_out(7U);
            return;
        }
        if (s.bRequest == CDC_GET_LINE_CODING && dir_in) {
            uint32_t n = (s.wLength < 7U) ? s.wLength : 7U;
            ep0_start_data_in(g_line_coding, n);
            return;
        }
        if (s.bRequest == CDC_SET_CONTROL_LINE_STATE) {
            g_dtr = (s.wValue & 1U) ? 1 : 0;
            ep0_start_status(1, 0);
            return;
        }
    }

    dwc3_ep_stall(PEP_EP0_OUT);
    ep0_start_setup();
}

static void handle_ep_event(uint32_t ev)
{
    uint32_t pep    = (ev >> 1) & 0x1fU;
    uint32_t evtid  = (ev >> 6) & 0x0fU;
    uint32_t status = (ev >> 12) & 0x0fU;

    if (pep == PEP_EP0_OUT || pep == PEP_EP0_IN) {
        if (evtid == DEPEVT_XFERNOTREADY) {
            if (status == DEPEVT_STATUS_STATUS &&
                (g_ep0_want_status_in || g_ep0_want_status_out)) {
                ep0_issue_status_trb();
            }
            return;
        }
        if (evtid == DEPEVT_XFERCOMPLETE) {
            if (pep == PEP_EP0_OUT) {
                g_ep0_out_active = 0;
            } else {
                g_ep0_in_active = 0;
            }
            if (g_ep0_state == EP0_ST_SETUP) {
                g_seen_flags |= (1U << 2);
                if (g_init_status < USB_DWC3_ST_SETUP) {
                    g_init_status = USB_DWC3_ST_SETUP;
                }
                handle_setup();
            } else if (g_ep0_state == EP0_ST_DATA_IN) {
                g_seen_flags |= (1U << 4);
                if (g_init_status < USB_DWC3_ST_DATA_IN) {
                    g_init_status = USB_DWC3_ST_DATA_IN;
                }
                ep0_start_status(0, 1);
            } else if (g_ep0_state == EP0_ST_DATA_OUT) {
                if (g_pending_class_out && g_ep0_expect_out == 7U) {
                    mem_copy(g_line_coding, g_ep0_buf, 7U);
                    g_pending_class_out = 0;
                }
                ep0_start_status(1, 1);
            } else {
                /* Status stage complete -> arm next setup packet. */
                ep0_start_setup();
            }
        }
        return;
    }

    if (pep == PEP_BULK_IN && evtid == DEPEVT_XFERCOMPLETE) {
        g_bulk_in_busy = 0;
        bulk_kick_in();
        return;
    }

    if (pep == PEP_BULK_OUT && evtid == DEPEVT_XFERCOMPLETE) {
        uint32_t rem = g_bulk_out_trb.size & 0x00ffffffU;
        uint32_t got = (rem <= BULK_BUF_SIZE) ? (BULK_BUF_SIZE - rem) : 0U;
        for (uint32_t i = 0; i < got; i++) {
            uint32_t next = (g_rx_head + 1U) & (RX_RING_SIZE - 1U);
            if (next == g_rx_tail) {
                break;
            }
            g_rx_ring[g_rx_head] = (char)g_bulk_out_buf[i];
            g_rx_head = next;
        }
        g_bulk_out_busy = 0;
        bulk_arm_out();
    }
}

static void handle_dev_event(uint32_t ev)
{
    uint32_t evtid = (ev >> 8) & 0x0fU;

    if (evtid == DEVT_USBRST || evtid == DEVT_DISCONNECT) {
        if (evtid == DEVT_USBRST) {
            g_seen_flags |= (1U << 0);
        }
        if (g_ep0_in_active) {
            dwc3_ep_end_xfer(PEP_EP0_IN, g_rsc_ep0_in);
            g_ep0_in_active = 0;
        }
        g_ep0_want_status_in = 0;
        g_ep0_want_status_out = 0;
        g_ep0_want_status_3stage = 0;
        uint32_t dcfg = dwc3_r(DWC3_DCFG);
        dcfg &= ~DCFG_DEVADDR_MASK;
        dwc3_w(DWC3_DCFG, dcfg);
        configure_data_eps(0);
        /* Do not restart an already-armed SETUP TRB during USB reset. */
        if (g_ep0_state != EP0_ST_SETUP || !g_ep0_out_active) {
            ep0_start_setup();
        }
    } else if (evtid == DEVT_CONNECTDONE) {
        g_seen_flags |= (1U << 1);
        /* Ensure EP0 max packet size for High-Speed (64 bytes). */
        dwc3_ep_cfg(PEP_EP0_OUT, DEPCFG_EP_TYPE_CTRL, EP0_MPS, 0U, 0U, 1);
        dwc3_ep_cfg(PEP_EP0_IN,  DEPCFG_EP_TYPE_CTRL, EP0_MPS, 1U, 0U, 1);
    }
}

/* -------------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------------- */
int usb_dwc3_read_probe(struct usb_dwc3_probe *out)
{
    if (!out) {
        return -1;
    }

    out->gdscr = mmio_read32(PLAT_USB3_GDSC);
    out->gsnpsid = 0U;
    out->gsts = 0U;
    out->dctl = 0U;
    out->dsts = 0U;

    if ((out->gdscr & GDSCR_PWR_ON) == 0U) {
        return -1;
    }

    out->gsnpsid = dwc3_r(DWC3_GSNPSID);
    out->gsts    = dwc3_r(DWC3_GSTS);
    out->dctl    = dwc3_r(DWC3_DCTL);
    out->dsts    = dwc3_r(DWC3_DSTS);

    return ((out->gsnpsid & DWC3_ID_MASK) == DWC3_ID_MAGIC) ? 0 : -1;
}

static void gcc_enable_cbcr(uintptr_t off)
{
    uintptr_t addr = PLAT_GCC_BASE + off;
    uint32_t v = mmio_read32(addr);
    if ((v & CBCR_CLK_ENABLE) == 0U) {
        mmio_write32(addr, v | CBCR_CLK_ENABLE);
        arch_mb();
    }
    for (uint32_t i = 0; i < 5000U; i++) {
        if ((mmio_read32(addr) & CBCR_CLK_OFF) == 0U) {
            break;
        }
        arch_delay_us(1U);
    }
}

#if defined(__has_include) && __has_include("qusb2_init.h")
#include "qusb2_init.h"
#define HAVE_QUSB2_INIT_SEQ 1
#else
#define HAVE_QUSB2_INIT_SEQ 0
#endif

static void qusb2_phy_cold_init(void)
{
#if HAVE_QUSB2_INIT_SEQ
    const size_t n = sizeof(g_qusb2_init_seq) / sizeof(g_qusb2_init_seq[0]);
    for (size_t i = 0; i < n; i++) {
        mmio_write32(PLAT_QUSB2_PHY_BASE + g_qusb2_init_seq[i][0],
                     g_qusb2_init_seq[i][1]);
        arch_mb();
    }
    arch_delay_us(200U);
#else
    uintptr_t pwr_reg = PLAT_QUSB2_PHY_BASE + QUSB2PHY_PORT_PWR_CTRL1;
    uint32_t pwr = mmio_read32(pwr_reg);
    pwr &= ~QUSB2PHY_PWR_CTRL1_PWR_DOWN;
    pwr |= QUSB2PHY_PWR_CTRL1_CLAMP_N;
    mmio_write32(pwr_reg, pwr);
    arch_mb();
    arch_delay_us(100U);
#endif
}

int usb_dwc3_console_init(void)
{
    struct usb_dwc3_probe probe;
    int gdscr_was_off = 0;
    probe.gdscr = mmio_read32(PLAT_USB3_GDSC);
    if ((probe.gdscr & GDSCR_PWR_ON) == 0U) {
        gdscr_was_off = 1;
        /* Cold boot: ABL skipped fastboot USB init, enable usb30_prim_gdsc
         * and core/interface GCC branch clocks before touching DWC3. */
        mmio_write32(PLAT_USB3_GDSC, probe.gdscr & ~GDSCR_SW_COLLAPSE);
        arch_mb();
        for (uint32_t i = 0; i < 10000U; i++) {
            probe.gdscr = mmio_read32(PLAT_USB3_GDSC);
            if ((probe.gdscr & GDSCR_PWR_ON) != 0U) {
                break;
            }
            arch_delay_us(1U);
        }
        if ((probe.gdscr & GDSCR_PWR_ON) == 0U) {
            g_init_status = USB_DWC3_ST_GDSC_OFF;
            return -1;
        }
    }

    /* Ensure all USB3 controller, NoC aggregator & PHY AHB clocks are running. */
    gcc_enable_cbcr(GCC_CFG_NOC_USB3_PRIM_AXI_CBCR);
    gcc_enable_cbcr(GCC_AGGRE_USB3_PRIM_AXI_CBCR);
    gcc_enable_cbcr(GCC_USB30_PRIM_MASTER_CBCR);
    gcc_enable_cbcr(GCC_USB30_PRIM_MOCK_UTMI_CBCR);
    gcc_enable_cbcr(GCC_USB3_PRIM_PHY_AUX_CBCR);
    gcc_enable_cbcr(GCC_USB_PHY_CFG_AHB2PHY_CBCR);

    int need_phy_init = gdscr_was_off ||
        ((mmio_read32(PLAT_QUSB2_PHY_BASE + QUSB2PHY_PORT_PWR_CTRL1) &
          QUSB2PHY_PWR_CTRL1_PWR_DOWN) != 0U);

    probe.gsnpsid = dwc3_r(DWC3_GSNPSID);
    if ((probe.gsnpsid & DWC3_ID_MASK) != DWC3_ID_MAGIC) {
        g_init_status = USB_DWC3_ST_BAD_ID;
        return -1;
    }

    /* Stop controller if ABL left it running. */
    dwc3_w(DWC3_DCTL, dwc3_r(DWC3_DCTL) & ~DCTL_RUN_STOP);

    /* Device-side soft reset (keeps clocks intact). */
    dwc3_w(DWC3_DCTL, DCTL_CSFTRST);
    int reset_ok = 0;
    for (uint32_t i = 0; i < 200000U; i++) {
        if ((dwc3_r(DWC3_DCTL) & DCTL_CSFTRST) == 0U) {
            reset_ok = 1;
            break;
        }
        arch_cpu_relax();
    }
    if (!reset_ok) {
        g_init_status = USB_DWC3_ST_RESET_TMO;
        return -1;
    }

    /* On cold boot (or if PHY is powered down), initialize QUSB2 HS PHY
     * after CSFTRST, then pulse GUSB2PHYCFG0.PHYSOFTRST so DWC3 re-latches it. */
    if (need_phy_init) {
        qusb2_phy_cold_init();
        uint32_t rst = dwc3_r(DWC3_GUSB2PHYCFG0);
        dwc3_w(DWC3_GUSB2PHYCFG0, rst | GUSB2PHYCFG_PHYSOFTRST);
        arch_mb();
        arch_delay_us(100U);
        dwc3_w(DWC3_GUSB2PHYCFG0, rst & ~GUSB2PHYCFG_PHYSOFTRST);
        arch_mb();
        arch_delay_us(100U);
    }

    /* Force Device mode, disable clock gating per DTS quirk. */
    uint32_t gctl = dwc3_r(DWC3_GCTL);
    gctl &= ~GCTL_PRTCAP_MASK;
    gctl |= GCTL_PRTCAP_DEVICE | GCTL_DSBLCLKGTNG;
    dwc3_w(DWC3_GCTL, gctl);

    /* Match DTS quirks: disable U2 SUSPHY/ENBLSLPM, ensure 8-bit UTMI timing. */
    uint32_t u2 = dwc3_r(DWC3_GUSB2PHYCFG0);
    u2 &= ~(GUSB2PHYCFG_SUSPHY | GUSB2PHYCFG_ENBLSLPM |
            GUSB2PHYCFG_PHYSOFTRST | GUSB2PHYCFG_PHYIF |
            GUSB2PHYCFG_TRDTIM_MASK);
    u2 |= GUSB2PHYCFG_TRDTIM_8BIT;
    dwc3_w(DWC3_GUSB2PHYCFG0, u2);

    uint32_t u3 = dwc3_r(DWC3_GUSB3PIPECTL0);
    u3 &= ~(GUSB3PIPECTL_SUSPHY | GUSB3PIPECTL_PHYSOFTRST);
    dwc3_w(DWC3_GUSB3PIPECTL0, u3);

    /* Force UTMI VBUS valid + SW_SESSVLD_SEL in QSCRATCH so DWC3 sees VBUS
     * and asserts the D+ pull-up after CSFTRST (DTS: qcom,vbus-valid-override). */
    uint32_t hs_ctrl = dwc3_r(QSCRATCH_HS_PHY_CTRL);
    hs_ctrl |= QSCRATCH_UTMI_VBUS_VLD | QSCRATCH_SW_SESSVLD_SEL;
    dwc3_w(QSCRATCH_HS_PHY_CTRL, hs_ctrl);
    arch_mb();

    /* Hold detached briefly so the host sees a fresh connect edge after fastboot. */
    arch_delay_ms(100U);

    /* High-Speed (USB 2.0) device mode, addr 0. */
    uint32_t dcfg = dwc3_r(DWC3_DCFG);
    dcfg &= ~(DCFG_SPEED_MASK | DCFG_DEVADDR_MASK | DCFG_NUMP_MASK);
    dcfg |= DCFG_SPEED_HS | (4U << DCFG_NUMP_SHIFT);
    dwc3_w(DWC3_DCFG, dcfg);

    /* Event buffer (polled: IRQ masked). */
    mem_zero(g_evbuf, sizeof(g_evbuf));
    g_ev_idx = 0U;
    dwc3_w(DWC3_GEVNTADRLO0, addr_lo(g_evbuf));
    dwc3_w(DWC3_GEVNTADRHI0, addr_hi(g_evbuf));
    dwc3_w(DWC3_GEVNTSIZ0, EVBUF_SIZE | GEVNTSIZ_INTMASK);
    dwc3_w(DWC3_GEVNTCOUNT0, 0U);

    /* Enable device events. */
    dwc3_w(DWC3_DEVTEN, DEVTEN_DISCONN | DEVTEN_USBRST | DEVTEN_CONNECTDONE);

    /* Configure EP0 OUT/IN and enable them. */
    (void)dwc3_ep_cmd(PEP_EP0_OUT, DEPCMD_STARTCFG, 0U, 0U, 0U);
    dwc3_ep_cfg(PEP_EP0_OUT, DEPCFG_EP_TYPE_CTRL, EP0_MPS, 0U, 0U, 0);
    dwc3_ep_cfg(PEP_EP0_IN,  DEPCFG_EP_TYPE_CTRL, EP0_MPS, 1U, 0U, 0);
    dwc3_ep_set_rsc(PEP_EP0_OUT);
    dwc3_ep_set_rsc(PEP_EP0_IN);
    dwc3_w(DWC3_DALEPENA, (1U << PEP_EP0_OUT) | (1U << PEP_EP0_IN));

    g_configured = 0;
    g_dtr = 0;
    g_ep0_out_active = 0;
    g_ep0_in_active = 0;
    g_ep0_want_status_in = 0;
    g_ep0_want_status_out = 0;
    g_ep0_want_status_3stage = 0;
    g_seen_flags = 0U;
    g_bulk_in_busy = 0;
    g_bulk_out_busy = 0;

    ep0_start_setup();

    /* Attach to host and wait for DEVCTRLHLT to clear. */
    dwc3_w(DWC3_DCTL, dwc3_r(DWC3_DCTL) | DCTL_RUN_STOP);
    for (uint32_t i = 0; i < 100000U; i++) {
        if ((dwc3_r(DWC3_DSTS) & DSTS_DEVCTRLHLT) == 0U) {
            break;
        }
        arch_cpu_relax();
    }
    g_event_count = 0U;
    g_init_status = USB_DWC3_ST_READY;
    g_inited = 1;
    return 0;
}

void usb_dwc3_poll(void)
{
    if (!g_inited) {
        return;
    }

    uint32_t count = dwc3_r(DWC3_GEVNTCOUNT0) & 0xffffU;
    if (count > 0U) {
        arch_mb();
        uint32_t done = 0U;
        while (done + 4U <= count) {
            uint32_t ev = g_evbuf[g_ev_idx];
            g_ev_idx = (g_ev_idx + 1U) & (EVBUF_WORDS - 1U);
            done += 4U;
            g_event_count++;
            if (g_init_status < USB_DWC3_ST_EVENTS) {
                g_init_status = USB_DWC3_ST_EVENTS;
            }

            if ((ev & 1U) == 0U) {
                handle_ep_event(ev);
            } else if (((ev >> 1) & 0x7fU) == 0U) {
                handle_dev_event(ev);
            }
        }
        dwc3_w(DWC3_GEVNTCOUNT0, done);
    }

    if (g_configured && g_dtr && !g_bulk_in_busy && g_tx_head != g_tx_tail) {
        bulk_kick_in();
    }
}

void usb_dwc3_putc(char c)
{
    if (c == '\n') {
        usb_dwc3_putc('\r');
    }
    uint32_t next = (g_tx_head + 1U) & (TX_RING_SIZE - 1U);
    if (next != g_tx_tail) {
        g_tx_ring[g_tx_head] = c;
        g_tx_head = next;
    }
    usb_dwc3_poll();
}

int usb_dwc3_getc(void)
{
    usb_dwc3_poll();
    if (g_rx_head == g_rx_tail) {
        return -1;
    }
    char c = g_rx_ring[g_rx_tail];
    g_rx_tail = (g_rx_tail + 1U) & (RX_RING_SIZE - 1U);
    return (int)(uint8_t)c;
}

int usb_dwc3_init_status(void)
{
    return g_init_status;
}

uint32_t usb_dwc3_event_count(void)
{
    return g_event_count;
}

uint32_t usb_dwc3_seen_flags(void)
{
    return g_seen_flags;
}

int usb_dwc3_is_configured(void)
{
    return g_configured;
}

int usb_dwc3_is_dtr(void)
{
    return g_dtr;
}
