# FG#12 Phoenix

OS bare-metal AArch64 viết từ đầu (không Linux, không libc) cho Xiaomi `phoenix`
(Redmi K30 4G / POCO X2, Snapdragon 730G / SM7150). Chạy được trên QEMU; **chưa từng
được thử trên máy thật.**

## Đã có

| Hạng mục | Trạng thái |
|---|---|
| Boot stub `arch/aarch64/boot.S`: giữ core 0, hạ EL2→EL1 nếu cần, set stack, dọn BSS, gọi `kernel_main(dtb)` | Đã test trên QEMU (cả khởi động ở EL1 và EL2) |
| **ARM64 Linux Image header** (magic `ARM\x64` tại offset 0x38, `image_size` do linker tính) | Đã kiểm tra bằng `od` trên binary; chưa test với ABL thật |
| Build 2 target: `PLATFORM=qemu` (nạp tại `0x40080000`) và `PLATFORM=phoenix` (`0x80080000`) | Cả hai build sạch, không warning |
| Driver UART PL011 (chỉ QEMU) | Chạy được |
| `drivers/fb.c`: tô hình chữ nhật lên framebuffer `cont_splash` (`0x9c000000`) | Mới build, **chưa chạy trên máy** |
| "Sign of life" trên phoenix (không cần UART/font): thanh xanh, N ô trắng = `CurrentEL`, ô xanh/tím = DTB hợp lệ/không | Mới build, **chưa chạy trên máy** |
| `scripts/mkbootimg_phoenix.sh`: đóng gói `build/fg12_boot.img` (header v2) | Mới kiểm tra logic script bằng stub; chưa chạy với `mkbootimg` thật |

Chưa có: exception vector, watchdog, MMU/cache, parser FDT, GICv3, timer, SMP/PSCI, driver
máy thật (UART GENI, SPMI/PMIC, UFS...). Chi tiết ở [docs/ROADMAP.md](docs/ROADMAP.md).

## Build & chạy

```sh
make                      # QEMU  -> build/fg12.{elf,bin}
make run                  # chạy QEMU (thoát: Ctrl+A rồi X)
make PLATFORM=phoenix     # máy thật -> build/phoenix/fg12.{elf,bin}
make img                  # build phoenix + đóng gói build/fg12_boot.img
```

Cần `aarch64-linux-gnu-gcc`, `qemu-system-aarch64`, và (cho `make img`) AOSP `mkbootimg`
trong `PATH` hoặc `MKBOOTIMG=/đường/dẫn/mkbootimg.py`.

## Các bước tiếp theo để boot lên board thật

Làm lần lượt; mỗi bước xong mới sang bước sau.

1. **An toàn trước.** Unlock bootloader (Mi Unlock). Backup `boot`, `dtbo`, `vbmeta`,
   `persist`, `modem*`, `efs`/`modemst*` (mất `persist`/`efs` là mất sensor/Wi-Fi/IMEI).
   Chỉ dùng `fastboot boot`, **không** `fastboot flash boot`.
2. **Lấy dữ liệu từ ROM gốc** (thư mục `stock/` đã được gitignore):
   ```sh
   unpack_bootimg --boot_img stock/boot.img --out stock/unpacked
   cp stock/unpacked/dtb stock/dtb
   ```
   Ghi lại `header_version`, `pagesize`, `kernel_offset`..., so với tham số trong
   `scripts/mkbootimg_phoenix.sh` và sửa nếu khác. Dump thêm `dtbo`.
3. **Xác minh các giá trị còn đoán** (đánh dấu `VERIFY` trong `include/platform.h`):
   địa chỉ framebuffer, độ phân giải 1080x2400, stride, thứ tự màu, RAM base.
   Nguồn đáng tin nhất là DT lúc chạy (`/sys/firmware/fdt` trên máy đang chạy Android/TWRP).
4. **Thử boot lần đầu:** `make img` rồi `fastboot boot build/fg12_boot.img`.
   Kết quả mong đợi: thanh xanh trên cùng, **1 ô trắng** (EL1), ô xanh (DTB hợp lệ).
5. **Đọc kết quả:**
   - Quay lại fastboot/Android ngay: ABL từ chối image (kiểm tra header/kích thước, AVB/vbmeta, tham số mkbootimg).
   - Màn hình đen rồi reset sau vài chục giây: có thể code đã chạy nhưng watchdog reset máy,
     hoặc không chạy; thử đổi màu để phân biệt.
   - Màu sai (đỏ↔xanh dương): đổi thứ tự pixel trong `fb.h`. Hình méo/xéo: stride sai.
6. **Khi đã thấy sign of life:** viết font bitmap để có console trên màn hình; exception vector
   in `ESR_EL1`/`ELR_EL1`/`FAR_EL1`; xử lý watchdog; rồi mới làm FDT parser, MMU, GICv3, timer,
   PSCI. Chi tiết trong [docs/ROADMAP.md](docs/ROADMAP.md).

Lưu ý: unlock bootloader không mở EL2. Code chạy ở EL1 dưới hypervisor/TrustZone của
Qualcomm; nhiều vùng thanh ghi bị bảo vệ và truy cập sai sẽ làm máy reset. Muốn thử
nghiệm EL2 thật, dùng QEMU (`-machine virt,virtualization=on`).
