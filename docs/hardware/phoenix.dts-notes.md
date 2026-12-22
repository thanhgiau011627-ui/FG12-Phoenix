# Xiaomi phoenix — device-tree notes (draft)

Hardware facts for `boards/phoenix/`, collected from the stock device tree and
from experiments on a real device. This file records **addresses and findings
only**; it does not reproduce firmware. Regenerate the source tree yourself with
`scripts/extract_stock.sh` (see [Provenance](#1-provenance)).

Status column: **verified** = exercised on real hardware by this project;
**dts** = read from the stock device tree, not yet exercised; **guess** = not
confirmed anywhere, do not rely on it.

## 1. Provenance

| Item | Value |
|---|---|
| Device | Xiaomi phoenix — Redmi K30 4G / POCO X2, Snapdragon 730G (SM7150) |
| Stock firmware | MIUI 13 / Android 12 (from `stock/hardware_notes.md`) |
| Boot image | Android boot image header v2 |
| DT blob in the image | 15 concatenated DTBs (APQ8016, DB820c, IPQ8074, MSM8916, Nexus 5X/6P, MSM8996, QCS410, QCS610, SA6155, SA6155P, SDMMAGPIE, SDMMAGPIEP, SM6150, SM6150P) |
| Phoenix entry | #11 of 15, `qcom,sdmmagpie` (model "Qualcomm Technologies, Inc. SDMMAGPIE SoC"), 397929 bytes at offset `0x19cb08` of the blob; same size as `stock/phoenix.dtb` |
| Selecting it | `scripts/extract_stock.sh --boot-img stock/boot.img` (reads the DTB section of the v2 image itself; match is exact: `qcom,sdmmagpie`, not `qcom,sdmmagpiep`) |
| Source SHA-256 | record the value `extract_stock.sh` prints for your image here: _TBD_ |

Do not match on the `msm8916` entry: `stock/dtb` starts with unrelated DTBs, and
decompiling it without splitting yields the first one (APQ8016) only.

## 2. Memory and load address

| Item | Value | Status |
|---|---|---|
| DRAM base | `0x80000000` | guess (consistent with the load address working) |
| Kernel load / link address | `0x80080000` | verified: ABL loads the image there and the kernel runs |
| DTB pointer | passed in `x0` by ABL, valid FDT, 8-byte aligned | verified |
| Entry privilege level | EL1 (EL2 is not available) | verified |
| Continuous-splash framebuffer | `0x9c000000`, 1080x2400, stride unconfirmed | dts / guess — never displayed (panel removed) |

The RAM banks and `/reserved-memory` regions are no longer hard-coded: the
kernel reads them from the DTB that ABL hands over (`fdt_get_memmap()`), and
prints them on boards that have a console.

`/reserved-memory` (stock `phoenix.dts` line 18399; `#address-cells = <2>`,
`#size-cells = <2>`, `ranges`). All entries seen so far are `removed-dma-pool`
with `no-map`: nothing here may be mapped or used as free memory.

| Region | Base | Size | Status |
|---|---|---|---|
| `hyp_region` | `0x85700000` | `0x600000` | dts |
| `xbl_aop_mem` | `0x85e00000` | `0x1ff000` | dts |
| `sec_apps_region` | `0x85fff000` | `0x1000` | dts |
| `smem` | `0x86000000` | `0x200000` | dts |
| `removed_region` | `0x86200000` | `0x2d00000` | dts |

_TODO: the list was cut after five entries. Print the rest with:_

```sh
awk 'NR>=18399{o=gsub(/\{/,"{"); c=gsub(/\}/,"}"); d+=o-c;
     if(/@[0-9a-f]+ \{|reg = |no-map|reusable|size = |alloc-ranges/) print NR": "$0;
     if(d==0 && NR>18399) exit}' stock/phoenix.dts
```

## 3. SPMI and PMICs

| Item | Value | Status |
|---|---|---|
| PMIC Arbiter core / chnls / obsrvr / cnfg | `0x0c440000` / `0x0c600000` / `0x0e600000` / `0x0c40a000` | verified (reads and writes work) |
| Observer offset for APID *n*, EE *e* | `0x10000*e + 0x80*n` | verified (the earlier `0x800*n` formula made reads fail) |
| Channel offset | `0x10000*n` | verified (writes work) |
| PM6150 (SID 0): REVID `0x0100`, PON `0x0800` | REVID read OK | verified |
| PM6150 (SID 1): vibrator `0x5300` (enable `+0x46`) | the device vibrates | verified |
| PM6150L (SID 5): flash LED `0xd300` | the torch has never lit | guess |
| Ownership table `0x0700 + 4*apid`, low 3 bits = owner EE | reported owner 0 (APPS) for PON and vibrator | unreliable — formula recalled from the Linux driver, not checked against it |

`phoenix.dts` contains two `qcom,power-on@800` nodes (stock lines 4476 and 4877);
the parent PMIC SIDs of each are not yet identified.

## 4. Power-on (PON) node

Compatible `qcom,qpnp-power-on`, `reg = <0x800 0x100>`, with `qcom,system-reset`,
`qcom,store-hard-reset-reason`, `qcom,kpdpwr-sw-debounce`, `qcom,pon-dbc-delay =
<0xf424>`. Key `pon_1` (power key) has `s1-timer 0x1180` and `s2-timer 0x7d0`,
`s2-type 7`; `pon_3` has `use-bark`. Holding the power key long enough therefore
triggers a PMIC hard reset, which is why the phone powers off while the kernel
runs.

`SOFT_RB_SPARE` (`0x088F`) read back as `0x02` on one boot and `0x00` on later
boots, so ABL writes it differently depending on how the boot was started.

## 5. IMEM

`qcom,msm-imem@146aa000`, `reg = <0x146aa000 0x1000>`, `ranges = <0 0x146aa000
0x1000>` (identity). Children seen: `mem_dump_table@10`, `dload_type@1c`,
`restart_reason@65c`, plus `boot_stats`, `kaslr_offset`, `pil` and `diag-dload`
(offsets not recorded). `restart_reason` is therefore at **`0x146aa65c`**.

## 6. Experiments on reboot-to-fastboot (negative results)

Recorded so they are not repeated.

| Experiment | Result |
|---|---|
| Write the "bootloader" reason (`<<1`) to PON `SOFT_RB_SPARE`, then PSCI `SYSTEM_RESET` | The device powers off as soon as the register is written. Writing the **same value back** does too. Reading it is safe. |
| Write `0x77665500` to IMEM `restart_reason`, then PSCI `SYSTEM_RESET` | The write succeeds and reads back, but the phone does not stop in fastboot (it never reappeared on USB). |

Both experiments remain in `boards/phoenix/signal.c` behind opt-in macros
(`PHOENIX_PON_EXPERIMENT`, `PHOENIX_IMEM_EXPERIMENT`, `PHOENIX_FASTBOOT_AFTER_MS`).
The supported way back to fastboot is Vol- + Power.

## 7. USB (DWC3, PHYs, clocks, regulators)

Extracted from `stock/phoenix.dts` (lines 610–619, 934–946, 4663–4740,
5945–5952, 13152–13497, 16443–16571). All entries are **dts** (not yet
exercised by this kernel).

### Controller & wrapper

| Item | Value | Status |
|---|---|---|
| MSM wrapper (`ssusb@a600000`, `qcom,dwc-usb3-msm`) | `0x0a600000`, size `0x100000` | dts |
| DWC3 core (`dwc3@a600000`, `snps,dwc3`) | `0x0a600000`, size `0xcd00` (`GSNPSID` = `0x5533xxxx`) | verified |
| DWC3 IRQ | GIC SPI `0x85` (133), type `0` | dts |
| Wrapper IRQs | `dp_hs_phy` `0x1e9`, `pwr_event` `0x82`, `ss_phy` `0x1e6`, `dm_hs_phy` `0x1e8` | dts |
| SMMU | `apps_smmu` SID `0x540`, `qcom,smmu-s1-bypass` | dts |
| Mode / max speed | `dr_mode = "otg"`, `maximum-speed = "super-speed"` | dts |
| Quirks | `snps,disable-clk-gating`, `snps,dis_u2_susphy_quirk`, `snps,dis_enblslpm_quirk`, `snps,has-lpm-erratum`, `snps,hird-threshold = 0x10`, `snps,usb3_lpm_capable`, `tx-fifo-resize` | dts |
| TX FIFO total / core clk | `qcom,dwc-usb3-msm-tx-fifo-size = 0x5328`; `core-clk-rate = 133.33 MHz` (`0x7f28155`), HS `66.67 MHz` (`0x3f940ab`) | dts |
| USB BAM (`qcom,usbbam@a704000`) | `0x0a704000`, size `0x17000`, IRQ SPI `0x84` (not needed for CDC-ACM) | dts |
| EUD (`qcom,msm-eud@88e0000`) | `0x088e0000` (`0x2000`), mode_mgr2 `0x088e4000` (`0x1000`), IRQ SPI `0x1ec` | dts |

### PHYs

| PHY | Compatible | Base / size | Extra regions | Status |
|---|---|---|---|---|
| QUSB2 HS PHY (`qusb@88e2000`) | `qcom,qusb2phy-v2` (`utmi`) | `0x088e2000`, `0x400` | efuse `0x00780200` (`4` B, bits 25..27), refgen `0x088e7014` (`4` B) | dts |
| QMP SS/DP combo PHY (`ssphy@88e8000`) | `qcom,usb-ssphy-qmp-dp-combo` | `0x088e8000`, `0x3000` | `qcom,vbus-valid-override` | dts |

Note: `qcom,qusb-phy-init-seq` and `qcom,qmp-phy-init-seq` are present in the
stock DTS (not duplicated here; keep them out of git and re-derive or read from
`stock/phoenix.dts` only if a cold PHY reset turns out to be required).

### Clocks, resets, GDSC

- GCC (`qcom,gcc@100000`): `0x00100000`, size `0x1f0000`.
  - Upstream `gcc-sm7150.c` CBCR offsets:
    - `gcc_cfg_noc_usb3_prim_axi_clk` = `0x0502c` (`0x0010502c`)
    - `gcc_usb30_prim_master_clk` = `0x0f010` (`0x0010f010`)
    - `gcc_usb30_prim_mock_utmi_clk` = `0x0f018` (`0x0010f018`)
    - `gcc_usb3_prim_phy_aux_clk` = `0x0f050` (`0x0010f050`)
    - `gcc_usb_phy_cfg_ahb2phy_clk` = `0x6a004` (`0x0016a004`)
    - `gcc_aggre_usb3_prim_axi_clk` = `0x8201c` (`0x0018201c`)
- PM6150 PON `PON_INT_RT_STS` (`SID 0`, `0x0810`, bit 0 `KPDPWR_N_SET`): **verified** (hold Power ~1.5 s cleanly triggers PSCI `SYSTEM_OFF`).
- `usb30_prim_gdsc` (`qcom,gdsc@10f004`): `0x0010f004`, size `0x4` (`qcom,poll-cfg-gdscr`) — **verified** `PWR_ON` set after `fastboot boot`.
- `QSCRATCH_HS_PHY_CTRL` (`0x0a6f8810`): **verified** — setting `UTMI_OTG_VBUS_VALID` (`bit 20`) and `SW_SESSVLD_SEL` (`bit 28`) after `DCTL.CSFTRST` brings up D+ pull-up and enumerates CDC-ACM (`USB\VID_1D6B&PID_0104\000001`, Windows `usbser.sys` `COM6`, `Status = OK`).
- `ssusb@a600000` clocks (GCC IDs): `core_clk` `0x8d`, `iface_clk` `0x15`, `bus_aggr_clk` `0x0b`, `utmi_clk` `0x8f`, `sleep_clk` `0x91`, `xo` `0x92`; reset: `core_reset` `0x04`.
- `qusb@88e2000` clocks: `ref_clk_src` (RPMh clk `0x00`), `cfg_ahb_clk` (GCC `0x97`); reset: `phy_reset` `0x09`.
- `ssphy@88e8000` clocks: `aux_clk` (GCC `0x93`), `pipe_clk` (GCC `0x96`), `ref_clk_src` (RPMh `0x00`), `ref_clk` (GCC `0x92`), `com_aux_clk` (GCC `0x95`), `cfg_ahb_clk` (GCC `0x97`); resets: `global_phy_reset` `0x05`, `phy_reset` `0x07`.

### Regulators & extcon

| Supply | Resource | Voltage / notes | Status |
|---|---|---|---|
| `USB3_GDSC` | `usb30_prim_gdsc` | `0x0010f004` | dts |
| `qusb`/`ssphy` `vdd` | `pm6150_l4` (`ldoa4`, RPMh) | `824 mV` – `920 mV` (`0xc92c0` – `0xe09c0`) | dts |
| `qusb` `vdda18` | `pm6150_l11` (`ldoa11`, RPMh) | `1.696 V` – `1.984 V` (`0x19e100` – `0x1e4600`) | dts |
| `qusb` `vdda33` | `pm6150_l17` (`ldoa17`, RPMh, parent `pm6150_l11`) | `3.0 V` min (`0x2dc6c0`) | dts |
| `ssphy` `core` | `pm6150l_l3` (`ldoc3`, RPMh) | `1.144 V` – `1.256 V` (`0x1174c0` – `0x132a40`) | dts |
| `extcon` | `qpnp-pdphy@1700`, `qpnp-smb5`, `msm-eud@88e0000` | Type-C / VBUS / EUD events | dts |

### Bring-up notes for bare-metal console

Because `fastboot boot` runs immediately before our kernel, ABL has already
enabled `usb30_prim_gdsc`, the GCC clocks, the PMIC rails, and the QUSB2 PHY.
A minimal **High-Speed (USB 2.0) polled device-mode** console can therefore
skip the QMP SS PHY and RPMh regulator drivers initially:

1. **Read-only probe**: read `usb30_prim_gdsc` (`0x0010f004`) and DWC3
   `GSNPSID` (`0x0a60c120`) + `GSTS`/`DCTL`/`DSTS`, report result by vibration.
2. **Polled DWC3 device mode**: reset/reconfigure `GCTL`, allocate a small
   event buffer (`GEVNTADRLO/HI`) and EP0/bulk TRBs in non-cacheable RAM
   (verify `apps_smmu` S1 bypass doesn't fault DMA), force High-Speed
   (`DCFG.DevSpd = HS`).
3. **Minimal CDC-ACM (or vendor bulk) gadget**: handle EP0 enumeration
   (`GET_DESCRIPTOR`, `SET_ADDRESS`, `SET_CONFIGURATION`, `SET_LINE_CODING`)
   and wire a ring-buffered `usb_console_putc()` into `boards/phoenix/board.c`.

## 8. Not yet extracted

Add each block here (address, source node, status) when a driver needs it:

- Interrupt controller (GICv3 distributor/redistributors) and the architected timer interrupts
- Console UART (Qualcomm GENI serial) and the pin controller (TLMM)
- Storage: UFS controller and PHY
- Full clock tree (GCC register offsets, RPMh) and regulators
- CPU topology and PSCI `cpu_on` details for SMP
