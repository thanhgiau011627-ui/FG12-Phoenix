# FG#12 Phoenix

OS bare-metal viết từ đầu (không Linux, không libc) cho Xiaomi `phoenix`
(Redmi K30 4G / POCO X2, Snapdragon 730G / SM7150), chia 3 tầng `arch/` – `boards/` – `kernel/`
để sau này thêm CPU và bo mạch mà không động vào lõi. Thiết kế đầy đủ (tiếng Anh):
**[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)**.

## Cấu trúc

```
arch/aarch64/     boot, vector ngoại lệ, timer lõi CPU, PSCI, linker script
boards/phoenix/   MMIO, SPMI/PMIC, rung/đèn, framebuffer, đóng gói boot image
boards/qemu-virt/ UART PL011, chạy thử bằng QEMU
kernel/           C thuần: điều phối boot, console, kiểm tra DTB, panic
include/hal/      hợp đồng arch.h / board.h giữa các tầng
```

## Trạng thái

| Hạng mục | Trạng thái |
|---|---|
| Boot stub + ARM64 Image header (magic tại offset 0x38) | Chạy trên QEMU **và máy thật** (ABL nhận image, vào `kernel_main` ở EL1) |
| Exception vector → `kernel_panic()` | Chạy trên QEMU; trên máy thật báo lỗi bằng đèn flash (chưa kiểm chứng, xem dưới) |
| Timer lõi CPU, PSCI reset/off | Timer chạy trên máy thật; PSCI chưa kiểm chứng |
| SPMI PMIC Arbiter v5 (đọc + ghi) | Chạy trên máy thật |
| Tín hiệu rung + nút Power | Chạy trên máy thật: báo boot một lần; giữ Power ~1,5 s để tắt máy |
| USB console (DWC3 CDC-ACM) | `fastboot boot`: Windows nhận `COM6`. Cold-boot (flash `boot`): **chưa xác nhận**. Echo RX/TX chưa kiểm chứng |
| Tự quay về fastboot | **Chưa được**: ghi PON làm máy tắt, ghi IMEM không có tác dụng. Dùng Vol- + Power (xem ARCHITECTURE.md) |
| Framebuffer `cont_splash` | Có code, **tắt mặc định** (`PHOENIX_FB_SIGNAL`), địa chỉ chưa xác minh |
| `scripts/check_layers.sh` | Chặn asm / địa chỉ phần cứng lọt vào `kernel/` |
| Parser FDT (`/memory`, `/reserved-memory`, `/memreserve/`) | Có, test trên host (ASan) và QEMU. Kernel in bản đồ bộ nhớ lấy từ DTB; trên phoenix chưa xem được vì chưa có console |

Tín hiệu rung trên phoenix (phát một lần khi boot):

| Nhịp | Ý nghĩa |
|---|---|
| 1 nhịp ngắn | `kernel_main` đã chạy |
| + 1 nhịp dài | DTB bootloader truyền vào hợp lệ |
| + 2 nhịp ngắn | Đọc REVID của PM6150 thành công |
| + 1 nhịp rất dài (1 s) | Khởi tạo USB lỗi (GDSC, ID hoặc reset DWC3) |
| Sau đó 2 nhịp ngắn | Host đã cấu hình xong USB |

Chưa có: watchdog, MMU/cache, GICv3 + ngắt timer, SMP, shell, PMM/scheduler. Chi tiết ở [docs/ROADMAP.md](docs/ROADMAP.md).

## Build & chạy

```sh
make                      # QEMU        -> build/qemu-virt/fg12.{elf,bin}
make run                  # chạy QEMU (thoát: Ctrl+A rồi X)
make BOARD=phoenix        # máy thật    -> build/phoenix/fg12.{elf,bin}
make img                  # build phoenix + đóng gói build/phoenix/fg12_boot.img
make check-layers         # kiểm tra quy tắc tách tầng
make test                 # test parser FDT trên máy host (cần dtc)
make test-qemu            # boot QEMU với 256M/512M/1G, kiểm tra bản đồ bộ nhớ
scripts/extract_stock.sh --boot-img stock/boot.img   # tách DTB phoenix từ firmware của bạn
```

Biến chọn cấu hình: `BOARD=` (thư mục trong `boards/`), `ARCH=` (thư mục trong `arch/`,
mặc định lấy từ board), `CROSS_COMPILE=`. `PLATFORM=qemu|phoenix` của bản cũ vẫn chạy
nhưng đã lỗi thời. Cần `aarch64-linux-gnu-gcc`, `qemu-system-aarch64`, và (cho `make img`)
`python3`, AOSP `mkbootimg` trong `PATH` hoặc `MKBOOTIMG=/đường/dẫn/mkbootimg.py`.

`make BOARD=phoenix` cần `stock/phoenix.dts` (xem bước 2 bên dưới): `scripts/gen_qusb2_init.py`
sinh `build/phoenix/qusb2_init.h` (bảng khởi tạo QUSB2 PHY) từ đó. File này không được commit.

Lưu ý: file ảnh nay nằm ở `build/phoenix/fg12_boot.img` (trước là `build/fg12_boot.img`).

## Thử trên máy thật

1. **An toàn trước.** Unlock bootloader (Mi Unlock). Backup `boot`, `dtbo`, `vbmeta`,
   `persist`, `modem*`, `efs`/`modemst*`. Nên thử bằng `fastboot boot` trước. `fastboot flash boot` ghi đè kernel Android, chỉ làm khi đã giữ `boot.img` gốc.
2. **Lấy DTB từ ROM gốc** (thư mục `stock/` đã gitignore). Script tự đọc DTB trong `boot.img` (header v2), không cần `unpack_bootimg`:
   ```sh
   scripts/extract_stock.sh --boot-img stock/boot.img
   ```
   Kết quả: `stock/dtb` (khối nối), `stock/phoenix.dtb` và `stock/phoenix.dts` (mục `qcom,sdmmagpie`), kèm mã SHA-256. Nếu `stock/dtb` cũ khác thì được giữ lại thành `stock/dtb.prev`. Đối chiếu `header_version`, `pagesize`, `kernel_offset`... với `boards/phoenix/mkimg.sh`.
3. **Đóng gói và nạp:**
   ```sh
   make img
   fastboot boot build/phoenix/fg12_boot.img
   ```
   Thử cold-boot (ghi vào phân vùng `boot`):
   ```sh
   fastboot flash boot build/phoenix/fg12_boot.img
   fastboot reboot
   ```
   Từ Windows có thể trỏ thẳng vào file trong WSL:
   `\\wsl.localhost\<distro>\home\<user>\fg12_phoenix\build\phoenix\fg12_boot.img`.
   Khôi phục: Vol- + Power vào fastboot rồi `fastboot flash boot <boot.img gốc>`.
4. **Đọc kết quả** bằng bảng mẫu rung ở trên.

Unlock bootloader không mở EL2: code chạy ở EL1 dưới hypervisor/TrustZone của Qualcomm,
nhiều vùng thanh ghi bị bảo vệ và truy cập sai có thể làm máy reset. Muốn thử nghiệm EL2
thật, dùng QEMU (`-machine virt,virtualization=on`).

## Thêm bo mạch / kiến trúc mới

Xem mục 8 của [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Tóm tắt: bo mạch mới là một
thư mục `boards/<tên>/` (không sửa `kernel/`); kiến trúc mới là một thư mục `arch/<tên>/`.
Tầng `soc/` là tuỳ chọn, tách ra khi có bo thứ hai dùng chung SoC (mục 9 trong tài liệu).
