<img width="1280" height="720" alt="2030042917594300" src="https://github.com/user-attachments/assets/04ff56a4-aa61-4733-b0e6-d79bfd6d2bbe" />

# Mario Teaches Typing NX

**Ported and Remastered by Bonano**

[English](#english) | [Tiếng Việt](#tiếng-việt)

---

## English

A standalone, native C++17 Nintendo Switch (`libnx`) engine reimplementation of **Mario Teaches Typing V1.1 (1992, MS-DOS, Interplay Productions)** — running directly on Switch hardware with **zero DOSBox emulation** and **zero external portlib dependencies** (`-lnx -lm` only).

### Features

- **1:1 Original 1992 DOS Visuals & Animations**:
  - Decodes original `.CRX` backgrounds, `.GSK`/`.GSO` & `.GCK`/`.GCO` sprites, `.BGS` multi-screen LZSS castle stages, `.ANI` 55-frame sky bonus cutscenes (`MOUT.ANI` / `LOUT.ANI` / `POUT.ANI`), `.GPO` palettes, `.FNT` bitmap fonts, `.VOC` voice samples, and `.XMI` MIDI music directly at runtime.
  - Full original DOS intro sequence (`LOGO.CRX` → `GREETBG.CRX` → zooming `MARIO` logo → `GREET.CRX` cast reveal → letter-by-letter `TEACHES TYPING` stamp + `WELCOME.VOC`).
  - All 3 classic worlds faithfully recreated: **Outside** (brick smashing, Koopas, full-screen Sky Bonus with 11 spinning coins), **Underwater** (swimming laps, Blooper & Biter chase, clamshell bonus), and **Castle** (Thwomps, silver pipe bends, pixel-accurate quicksand pit, and Stage Clear fireworks).
  - Playable as **Mario**, **Luigi**, or **Princess Peach**.
- **Remastered for Nintendo Switch Controllers**:
  - Replaces keyboard typing with 3 progressive controller button tiers using exact Nintendo layout (`X` Top, `A` Right, `B` Bottom, `Y` Left):
    - **Tier 1 — Outside (Beginner)**: 4 buttons (`A`, `B`, `X`, `Y`)
    - **Tier 2 — Underwater (Intermediate)**: 8 buttons (`A`, `B`, `X`, `Y` + `D-Pad`)
    - **Tier 3 — Castle (Advanced)**: 12 buttons (`A`, `B`, `X`, `Y` + `D-Pad` + `L`, `R`, `ZL`, `ZR`)
  - Includes **Practice Chalkboard**, **Report Card**, **Options**, and **Controller Guide**.
- **Crisp Native 1280×720 Rendering**:
  - Nearest-neighbor 320×200 → 960×720 centered 4:3 output directly via `libnx` linear framebuffer.

### Installation (Nintendo Switch)

> **Important**: No copyrighted 1992 game files are included in this repository or in the GitHub Release `.nro`. You must provide your own legally owned copy of **Mario Teaches Typing V1.1 (1992, MS-DOS)**.

1. Download the clean release `MarioTypingNX.nro` (or `MarioTypingNX-v4.4.5-Switch-Clean.zip`) from **Releases**.
2. Copy `MarioTypingNX.nro` to your Switch SD card:
   ```text
   sdmc:/switch/MarioTypingNX/MarioTypingNX.nro
   ```
3. Copy your original 1992 MS-DOS *Mario Teaches Typing V1.1* files (`MAINMENU.CRX`, `OUTSIDE.CRX`, `OUTSKY.CRX`, `WATER.CRX`, `CASTLE.CRX`, `CASTLE.BGS`, `WALKING.GSO`, `WALKING.GSK`, `MOUT.ANI`, `LOUT.ANI`, `POUT.ANI`, `*.GPO`, `*.FNT`, `*.VOC`, `*.XMI`, `*.LEE`, etc.) into:
   ```text
   sdmc:/switch/MarioTypingNX/data/
   ```
4. Launch **Mario Teaches Typing NX** from the Homebrew Menu.

*(If the `data/` folder is missing, the app displays a clear on-screen prompt instead of crashing.)*

<img width="1280" height="720" alt="2030042918263700" src="https://github.com/user-attachments/assets/6e15b3ea-bf45-437b-a512-57752ebbc6f0" />

### Building from Source

#### Prerequisites
- [devkitPro](https://devkitpro.org/) with `switch-dev` (`devkitA64`, `libnx`, `switch-tools`).
- **No portlibs (SDL2/EGL) required** for Nintendo Switch builds.

#### Linux / macOS / MSYS2
```bash
export DEVKITPRO=/opt/devkitpro
make -j$(nproc)
```

#### Windows (PowerShell / Batch)
Double-click `build_windows.bat` or run:
```powershell
.\build_windows.ps1
```
*(Pass `-EmbedRomFS` if you placed your own DOS files in `romfs/` and want a single self-contained `.nro` for personal use.)*

#### GitHub Actions (CI)
Pushing to `main` or creating a tag automatically runs `.github/workflows/build.yml` inside `devkitpro/devkita64:latest` and uploads the clean `MarioTypingNX.nro` artifact.

### Legal Disclaimer
This project is an independent, non-commercial open-source engine reimplementation created for educational and preservation purposes. **Mario Teaches Typing** and all related characters, graphics, audio, and trademarks belong to **Nintendo** and **Interplay Productions**. No proprietary game assets are distributed here.

---

## Tiếng Việt

Bản port & remaster native viết bằng C++17 thuần (`libnx`) cho **Nintendo Switch** của tựa game kinh điển **Mario Teaches Typing V1.1 (1992, MS-DOS, Interplay Productions)** — chạy trực tiếp trên phần cứng Switch **không qua giả lập DOSBox** và **không cần thư viện portlib ngoài** (chỉ dùng `-lnx -lm`).

### Tính năng nổi bật

- **Đồ họa & Hoạt cảnh 1:1 chuẩn bản DOS 1992**:
  - Giải mã trực tiếp tài nguyên gốc lúc chạy: nền `.CRX`, sprite `.GSK`/`.GSO` & `.GCK`/`.GCO`, màn lâu đài đa cảnh nén LZSS `.BGS`, hoạt cảnh lên trời 55 frame `.ANI` (`MOUT.ANI` / `LOUT.ANI` / `POUT.ANI`), bảng màu `.GPO`, font `.FNT`, giọng nói `.VOC` và nhạc MIDI `.XMI`.
  - Đầy đủ đoạn Intro DOS gốc (`LOGO.CRX` → `GREETBG.CRX` → chữ `MARIO` phóng to thu nhỏ → dàn nhân vật `GREET.CRX` → đóng dấu từng chữ `TEACHES TYPING` + giọng `WELCOME.VOC`).
  - Tái hiện trọn vẹn 3 màn chơi kinh điển: **Outside** (đập gạch, rùa Koopa, màn lên trời toàn màn hình với 11 đồng xu xoay), **Underwater** (bơi lội, mực Blooper & cá Biter đuổi theo, vỏ sò thưởng), và **Castle** (tảng đá Thwomp, ống bạc uốn cong, hố cát lún chuẩn pixel, và màn pháo hoa về đích).
  - Chọn chơi được cả 3 nhân vật: **Mario**, **Luigi**, và **Princess Peach**.
- **Remaster lối chơi chuẩn tay cầm Nintendo Switch**:
  - Chuyển đổi hoàn toàn từ gõ bàn phím sang 3 cấp độ bấm nút theo đúng bố cục tay cầm Nintendo (`X` Trên, `A` Phải, `B` Dưới, `Y` Trái):
    - **Cấp 1 — Outside (Cơ bản)**: 4 nút (`A`, `B`, `X`, `Y`)
    - **Cấp 2 — Underwater (Trung bình)**: 8 nút (`A`, `B`, `X`, `Y` + `D-Pad`)
    - **Cấp 3 — Castle (Nâng cao)**: 12 nút (`A`, `B`, `X`, `Y` + `D-Pad` + `L`, `R`, `ZL`, `ZR`)
  - Tích hợp đầy đủ **Bảng luyện tập (Practice)**, **Bảng điểm (Report Card)**, **Tùy chọn (Options)** và **Hướng dẫn nút bấm (Controller Guide)**.
- **Hiển thị 1280×720 sắc nét**:
  - Xuất hình 320×200 → 960×720 tỷ lệ 4:3 căn giữa, phóng pixel sắc nét trực tiếp qua linear framebuffer của `libnx`.

### Hướng dẫn cài đặt trên Nintendo Switch

> **Lưu ý bản quyền**: Repo này và file `.nro` phát hành trên GitHub **không bao gồm** dữ liệu game bản quyền năm 1992. Bạn cần tự chép các file từ bản **Mario Teaches Typing V1.1 (1992, MS-DOS)** hợp pháp của mình.

1. Tải file sạch `MarioTypingNX.nro` (hoặc `MarioTypingNX-v4.4.5-Switch-Clean.zip`) ở mục **Releases**.
2. Chép `MarioTypingNX.nro` vào thẻ nhớ Switch theo đường dẫn:
   ```text
   sdmc:/switch/MarioTypingNX/MarioTypingNX.nro
   ```
3. Chép toàn bộ file dữ liệu gốc MS-DOS *Mario Teaches Typing V1.1* (`MAINMENU.CRX`, `OUTSIDE.CRX`, `OUTSKY.CRX`, `WATER.CRX`, `CASTLE.CRX`, `CASTLE.BGS`, `WALKING.GSO`, `WALKING.GSK`, `MOUT.ANI`, `LOUT.ANI`, `POUT.ANI`, `*.GPO`, `*.FNT`, `*.VOC`, `*.XMI`, `*.LEE`, ...) vào thư mục:
   ```text
   sdmc:/switch/MarioTypingNX/data/
   ```
4. Mở **Mario Teaches Typing NX** từ Homebrew Menu và thưởng thức.

*(Nếu chưa chép thư mục `data/`, game sẽ hiển thị thông báo hướng dẫn đường dẫn trên màn hình chứ không bị văng lỗi.)*

### Hướng dẫn tự biên dịch từ mã nguồn (Build from Source)

#### Yêu cầu
- Cài đặt [devkitPro](https://devkitpro.org/) gói `switch-dev` (`devkitA64`, `libnx`, `switch-tools`).
- **Không cần cài thêm portlibs (SDL2/EGL)** khi build bản Switch.

#### Trên Linux / macOS / MSYS2
```bash
export DEVKITPRO=/opt/devkitpro
make -j$(nproc)
```

#### Trên Windows (PowerShell / Batch)
Nhấn đúp file `build_windows.bat` hoặc chạy bằng PowerShell:
```powershell
.\build_windows.ps1
```
*(Thêm tham số `-EmbedRomFS` nếu bạn đặt sẵn file DOS của mình trong thư mục `romfs/` và muốn đóng gói thành 1 file `.nro` gộp để tự dùng cá nhân.)*

#### Tự động build bằng GitHub Actions (CI)
Khi push lên nhánh `main` hoặc tạo tag phiên bản, `.github/workflows/build.yml` sẽ tự động biên dịch bằng container `devkitpro/devkita64:latest` và xuất file `MarioTypingNX.nro` sạch ở mục Actions.

### Miễn trừ trách nhiệm bản quyền
Dự án này là mã nguồn mở phi thương mại viết lại engine phục vụ mục đích học tập và bảo tồn game cổ điển. **Mario Teaches Typing** cùng toàn bộ hình ảnh, nhân vật, âm thanh và nhãn hiệu thuộc bản quyền của **Nintendo** và **Interplay Productions**. Không có bất kỳ tài nguyên game có bản quyền nào được phân phối trong kho lưu trữ này.
