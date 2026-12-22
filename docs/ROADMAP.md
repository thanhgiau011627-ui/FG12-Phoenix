# Lộ trình chi tiết (FG#12 Phoenix)

OS bare-metal viết từ đầu (không Linux, không libc) cho **Xiaomi `phoenix`**
(Redmi K30 4G / POCO X2, Snapdragon 730G / SM7150).

> Kiến trúc 3 tầng `arch/` – `boards/` – `kernel/`: xem [ARCHITECTURE.md](ARCHITECTURE.md).  
> Ghi chép phần cứng & địa chỉ đã kiểm chứng: xem [hardware/phoenix.dts-notes.md](hardware/phoenix.dts-notes.md).  
> Hướng dẫn build & chạy nhanh: xem [README.md](../README.md).

---

## Tổng quan tiến độ

| Giai đoạn | Hạng mục | Trạng thái | Ghi chú thực tế |
|---|---|---|---|
| **1** | Dual-target (`qemu-virt` / `phoenix`) + `fg12_boot.img` v2 | **Hoàn thành** | ABL nạp image ở `0x80080000`, vào `kernel_main()` ở EL1. Đã flash thẳng phân vùng `boot` thành công |
| **2** | Sign of Life (SPMI/PMIC, rung, nút Power Off) | **Hoàn thành** | Báo boot 1 lần (`1 ngắn + 1 dài + 2 ngắn`), im lặng sau đó. Giữ **Power ~1.5s** → PSCI `SYSTEM_OFF` tắt hẳn |
| **3** | USB Console DWC3 (High-Speed CDC-ACM) | **Hoàn thành (`fastboot boot`) / Đang hoàn thiện (cold-boot)** | `fastboot boot`: Windows nhận **`USB\VID_1D6B&PID_0104\000001` (`COM6`, Status `OK`)**. Cold-boot: đã bật `usb30_prim_gdsc`, 6 clock GCC và `QUSB2 PHY`, còn cần kiểm chứng thêm hoặc RPMh LDO rails (`pm6150_l4/l11/l17`) |
| **4** | Parser FDT + Exception Vector + Timer + PSCI | **Hoàn thành nền tảng** | Đọc `/memory`, `/reserved-memory`, `/memreserve/` (test ASan trên host + QEMU). Chưa có MMU/cache, GICv3, PMM |
| **5** | OS Console Shell (`kernel/shell.c`) | **Sắp làm** | Đợi xác nhận RX/TX ổn định trên `COM6` |
| **6** | Host Bridge + LLMAPI + AI Agents | **Kế hoạch** | Cầu nối USB serial ↔ host daemon Python ↔ LLM API & tool calls |
| **7** | Camera & Cloudflare | **Kế hoạch** | Ngắn hạn qua host/Cloudflare Tunnel; dài hạn driver CSI-2/CCI/Spectra bare-metal |

---

## Chi tiết từng giai đoạn

### Giai đoạn 1: Dual-target & Boot Image v2 — **Hoàn thành**
- [x] Header ARM64 Linux Image 64-byte (magic `ARM\x64` tại offset `0x38`).
- [x] Tách build `BOARD=qemu-virt` (`0x40080000`) và `BOARD=phoenix` (`0x80080000`).
- [x] Đóng gói `build/phoenix/fg12_boot.img` (header v2, `pagesize = 4096`) bằng `boards/phoenix/mkimg.sh`.
- [x] Tách `stock/phoenix.dtb` / `stock/phoenix.dts` từ `stock/boot.img` bằng `scripts/extract_stock.sh` (giữ `stock/` git-ignored).
- [x] Kiểm chứng cả `fastboot boot` và `fastboot flash boot` trên máy thật.

### Giai đoạn 2: Sign of Life & Power Off — **Hoàn thành**
- [x] Driver SPMI PMIC Arbiter v5 (đọc + ghi) trên `0x0c440000` / `0x0c600000` / `0x0e600000`.
- [x] Đọc REVID của PM6150 (`SID 0`, `0x0100`).
- [x] Rung qua Vibrator LDO (`SID 1`, `0x5300`) báo boot **1 lần duy nhất** (bỏ rung lặp vô hạn).
- [x] Đọc **chỉ-đọc** `PON_INT_RT_STS` (`SID 0`, `0x0810`, bit 0 `KPDPWR_N_SET`): giữ nút **Power ~1.5s** để gọi PSCI `SYSTEM_OFF` (tắt hẳn máy).
- [ ] Reboot tự động về fastboot (PON write làm tắt máy, IMEM `restart_reason` bị ABL bỏ qua — hiện dùng **Vol- + Power**).

### Giai đoạn 3: USB Console DWC3 (CDC-ACM) — **Đang hoàn thiện cold-boot**
- [x] Trích xuất node USB3 (`ssusb@a600000`, `dwc3@a600000`, `qusb@88e2000`, `ssphy@88e8000`, `usb30_prim_gdsc`, clocks, regulators) vào [hardware/phoenix.dts-notes.md](hardware/phoenix.dts-notes.md).
- [x] Driver DWC3 polled device-mode High-Speed (`boards/phoenix/usb_dwc3.{h,c}`) với ring buffer TX 4 KiB / RX 512 B, giữ banner boot tới khi host bật **DTR**.
- [x] Fix `QSCRATCH_HS_PHY_CTRL` (`0x0a6f8810`: `UTMI_OTG_VBUS_VALID | SW_SESSVLD_SEL`), tách riêng TRB EP0 OUT/IN, `DEPCMD_ENDXFER` khi reset, và xử lý Status stage theo `XferNotReady(STATUS)`.
- [x] **Đã kiểm chứng trên máy thật (`fastboot boot`)**: Windows nhận `USB\VID_1D6B&PID_0104\000001` → **`COM6` (`Status = OK`)**.
- [x] Bật mặc định `-DPHOENIX_USB_CONSOLE=1` trong `boards/phoenix/board.mk`.
- [x] Cold-boot bring-up: bật `usb30_prim_gdsc` (`0x0010f004`), 6 nhánh clock GCC USB3 từ `gcc-sm7150.c`, chạy `qusb2_phy_cold_init()` (sinh từ `stock/phoenix.dts` vào `build/phoenix/qusb2_init.h`), pulse `GUSB2PHYCFG0.PHYSOFTRST`, ép `8-bit UTMI` (`TRDTIM = 9`).
- [ ] **Cần kiểm chứng trên máy thật**: `COM6` tự lên sau `fastboot flash boot` + `fastboot reboot` (nếu vẫn thiếu, bước tiếp theo là driver **RPMh TCS** tại `0x18220000` để bật 3 rail `pm6150_l4`, `pm6150_l11`, `pm6150_l17` cấp nguồn cho QUSB2 PHY).
- [ ] Kiểm chứng echo RX/TX 2 chiều trên `COM6`.

### Giai đoạn 4: Lõi Kernel AArch64 — **Nền tảng xong, mở rộng tiếp**
- [x] Exception vector (`VBAR_EL1`) → `kernel_panic()`.
- [x] Parser FDT (`/memory`, `/reserved-memory`, `/memreserve/`) + unit test host (ASan/UBSan) & QEMU.
- [x] ARMv8 Generic Timer & PSCI `SYSTEM_OFF` / `SYSTEM_RESET`.
- [ ] MMU 4 cấp + I/D-Cache (giữ vùng DMA USB non-cacheable hoặc flush/invalidate).
- [ ] GICv3 (`GICD`/`GICR`) + ngắt timer định kỳ.
- [ ] PMM + Heap allocator & SMP (`CPU_ON` qua PSCI).

### Giai đoạn 5: Interactive OS Console Shell — **Sắp làm**
- [ ] Thêm `board_getc()` vào `include/hal/board.h` (QEMU PL011 + Phoenix USB CDC-ACM).
- [ ] Viết `kernel/shell.c` (C thuần, chạy chung QEMU và `phoenix`).
- [ ] Các lệnh nền: `help`, `info`, `memmap`, `pmic`, `vib <ms>`, `reboot`, `poweroff`.

### Giai đoạn 6: Host Bridge, LLMAPI & AI Agents — **Kế hoạch**
- [ ] Giao thức framing gọn trên `COM6` (tách log kernel, `LLM_REQ`/`LLM_RES`, `TOOL_CALL`/`TOOL_RES`).
- [ ] `tools/host_bridge.py`: nối `COM6` ↔ **LLMAPI** (OpenAI-compatible / Gemini / local).
- [ ] Vòng lặp AI Agent gọi tool trực tiếp xuống phần cứng thật (`info`, `pmic`, `vib`, `read_reg` allowlist...).
- [ ] Lưu trữ cơ bản (RAMDisk trước, UFS/SD sau) để agent đọc/ghi file.

### Giai đoạn 7: Camera & Cloudflare — **Kế hoạch**
- [ ] **Ngắn hạn**: Expose Host Bridge qua **Cloudflare Tunnel / Workers** để điều khiển & chat với Agent trên `phoenix` từ xa; dùng luồng ảnh test/webcam host để dựng pipeline Vision Agent.
- [ ] **Dài hạn (bare-metal)**: Trích xuất `qcom,camcc`, `cci`, `csiphy` từ `stock/phoenix.dts`; phát triển sau khi đã ổn định MMU, GICv3, I2C/CCI, RPMh regulator và PMM/DMA.
