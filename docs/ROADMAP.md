# Lộ trình chi tiết (FG#12 Phoenix)

> Đây là roadmap dài hạn, giữ nguyên từ README cũ. Trạng thái hiện tại và các bước boot máy thật nằm trong [README.md](../README.md). Lưu ý: file `hardware_notes.md` được nhắc bên dưới chưa có trong repo.

Giai đoạn 1: Hỗ trợ dual-target (qemu / phoenix) và đóng gói fg12_boot.img

Trước khi chạy code trên máy thật, bootloader (ABL) của Qualcomm cần nhận diện đúng định dạng kernel ARM64 và nạp vào vùng RAM trống:

Thêm 64-byte ARM64 Linux Image header vào boot.S:
Bổ sung header chuẩn ARM64 ở đầu section .text.boot (lệnh nhảy b _start, text_offset = 0x80000, image_size, flags = 0xa, magic "ARM\x64" ở offset 0x38). Header này tương thích cả với QEMU lẫn ABL trên máy thật.
Tách target PLATFORM=qemu và PLATFORM=phoenix trong Makefile & linker.ld:
qemu: địa chỉ liên kết 0x40080000.
phoenix: địa chỉ liên kết 0x80080000 (nằm gọn trong vùng RAM trống 0x80000000–0x85700000, tránh xa các vùng reserved-memory TZ/Hyp/Modem/DSP từ 0x85700000–0xa1600000 đã ghi trong hardware_notes.md).
Đóng gói build/fg12_boot.img & kiểm tra dtbo:
Dùng mkbootimg (hoặc script Python tạo Android Boot Image v2) với --pagesize 4096 --header_version 2 --base 0x00000000 --kernel_offset 0x00008000 --ramdisk_offset 0x01000000 --tags_offset 0x00000100 --dtb_offset 0x01f00000, đính kèm blob dtb gốc từ boot.img để ABL áp dụng dtbo và điền node /memory trước khi truyền DTB qua x0.
Nên dump thêm phân vùng dtbo (dtbo.img) từ máy/ROM để xác nhận chính xác thông số riêng của bo mạch phoenix (IC rung, Flash LED, địa chỉ framebuffer).
Quy tắc an toàn: Khi thử nghiệm, luôn dùng fastboot boot build/fg12_boot.img để chạy trực tiếp trên RAM, không flash đè lên phân vùng boot thật cho đến khi kernel ổn định.
Giai đoạn 2: Tạo "Sign of Life" trên máy thật (chưa cần màn hình)

Trên điện thoại thương mại thường không có cổng UART hàn sẵn, nên bước đầu tiên khi boot vào kernel_main() là tạo tín hiệu vật lý để biết CPU đã chạy tới code C của bạn:

Viết driver SPMI PMIC Arbiter (0x0c440000 / chnls 0x0c600000 / obsrvr 0x0e600000):
Kiểm tra giao tiếp bằng cách đọc REVID của PM6150 (SID 0x00, offset 0x100) và PM6150L (SID 0x04/0x05).
Kích hoạt tín hiệu phản hồi:
Flash LED (PM6150L, SID 0x05, 0xd300): Nháy đèn flash sau (ví dụ: nháy 1 lần ở EL1, 2 lần khi vào kernel_main(), nháy nhanh liên tục khi rơi vào exception handler).
Vibrator LDO (PM6150, SID 0x01, 0x5300): Rung ngắn báo hiệu boot thành công (nên đối chiếu dtbo.img trước xem máy dùng LDO này hay IC LRA I2C rời).
Giai đoạn 3: Dựng lõi Kernel AArch64 (test kỹ trên QEMU trước)
Bảng Vector ngoại lệ (VBAR_EL1):
Bắt Sync/IRQ/FIQ/SError ở EL1 để chẩn đoán Data Abort / Instruction Abort (trên QEMU in qua uart.c, trên máy thật nháy mã lỗi qua Flash LED hoặc ghi ra màn hình).
FDT Parser + MMU & Cache (SCTLR_EL1):
Đọc FDT tại dtb_addr (x0) lúc runtime để lấy chính xác vùng RAM từ /memory và các vùng cấm chạm từ /reserved-memory.
Dựng bảng trang 4 cấp (granule 4 KiB), map RAM là Normal Cacheable và vùng MMIO (SPMI, GICv3, Timer, TLMM, cont_splash) là Device-nGnRnE, rồi bật MMU + I/D-Cache.
Ngắt & Bộ định thời (GICv3 + ARMv8 Generic Timer):
Driver GICv3 (GICD = 0x17a00000, GICR = 0x17a60000, stride 0x20000 trên phoenix).
Timer tick định kỳ dựa trên CNTFRQ_EL0 (19.2 MHz trên phoenix).
Cấp phát bộ nhớ (PMM + Heap):
Page allocator quản lý RAM trống sau khi loại trừ kernel, DTB và reserved-memory.
Giai đoạn 4: Console màn hình qua cont_splash Framebuffer
Trước khi phải viết driver MIPI DSI + Snapdragon DPU phức tạp, bạn có thể tận dụng màn hình splash đã được ABL bật sẵn:
Vùng cont_splash_region được khai báo tại 0x9c000000 (23 MiB trong phoenix.dts).
Khi đọc FDT lúc boot (hoặc kiểm tra dtbo), kiểm tra node framebuffer / thông số độ phân giải (1080x2400, pixel format, stride), sau đó vẽ font bitmap (ví dụ 8×16) trực tiếp lên bộ đệm này.
Từ thời điểm có console trên màn hình điện thoại, bạn có thể in trực tiếp địa chỉ DTB thật, thanh ghi ELR_EL1/ESR_EL1, memory map, và log driver mà không cần cáp debug.
Giai đoạn 5: Đa nhiệm, Đa nhân (SMP), Lưu trữ & User-space (EL0)
Multitasking: Task struct, context switch (x19–x30, sp, elr_el1, spsr_el1), preemptive scheduler trên timer IRQ.
Đa nhân (SMP qua PSCI): Gọi SMC (arm,psci-1.0, CPU_ON) đánh thức các nhân còn lại (6× A55 + 2× A76), khởi tạo GICR và stack riêng cho từng core.
Lưu trữ & Tách User-space: Bắt đầu từ RAMDisk (initrd trong boot.img) để nạp file/chương trình trước khi làm driver UFS (0x1d84000) hoặc SDCard (0x8804000), rồi thêm SVC syscall và chạy tiến trình ở EL0.