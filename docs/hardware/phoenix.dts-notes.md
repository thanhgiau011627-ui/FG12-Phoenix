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

## 7. Not yet extracted

Add each block here (address, source node, status) when a driver needs it:

- Interrupt controller (GICv3 distributor/redistributors) and the architected timer interrupts
- Console UART (Qualcomm GENI serial) and the pin controller (TLMM)
- USB: DWC3 controller, HS/SS PHYs, the clocks and regulators they need — the intended console path
- Storage: UFS controller and PHY
- Clock controllers (GCC, RPMh) and regulators
- CPU topology and PSCI `cpu_on` details for SMP
