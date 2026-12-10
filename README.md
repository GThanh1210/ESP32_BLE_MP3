# ESP32 BLE MP3 Player

Máy nghe nhạc dùng ESP32: phát file WAV từ thẻ nhớ SD ra loa qua **I2S**, điều khiển từ điện thoại bằng **BLE GATT (NimBLE)**.

## Tính năng

- Phát WAV (PCM, 16 bit, stereo) từ thẻ SD qua SPI
- Điều khiển qua BLE: Play, Pause, Stop, Next, Previous
- Tự đọc sample rate trong header WAV và chỉnh clock I2S khi khác 44.1 kHz
- Bỏ qua các chunk phụ (`LIST`, `INFO`, `JUNK`) để tìm chunk `data`

## Phần cứng

ESP32, module microSD (SPI), mạch khuếch đại I2S (TODO: ghi tên), loa.
Chân GPIO khai báo trong `components/I2S/I2S.h` và `components/SD_Card/SD_Card.h`.

## Cấu trúc

```
GATT_MP3/
├── main/GATT_MP3.c      # app_main, task phát nhạc, queue lệnh, đọc WAV
└── components/
    ├── Gatt_Gap/        # NimBLE: quảng bá, GATT service, callback ghi
    ├── I2S/             # khởi tạo I2S (master, 44.1 kHz, 16 bit stereo)
    └── SD_Card/         # khởi tạo SPI và mount thẻ SD tại /sdcard
```

## Kiến trúc

```
Điện thoại ─ BLE write ─► callback NimBLE ─► queue ─► audio_player_task ─► SD ─► I2S ─► loa
```

- Callback BLE chỉ gửi lệnh vào queue (timeout 0) rồi thoát, không đụng tới file hay I2S.
- Task phát nhạc (ghim lõi 1) chạy máy trạng thái `STOP / PLAY / PAUSE`, đọc từng khối 16 KB từ SD.
- `main` đăng ký hàm xử lý qua `GATT_RegisterWriteCallBack()`, nên module BLE không phụ thuộc trình phát.

## Giao tiếp BLE

Tên thiết bị `NThanh` | Service `0x2026` | Characteristic `0x1210` (Read, Write, Notify)

Ghi 1 byte lệnh:

| Byte | Lệnh |
|---|---|
| `0x00` | Play (hoặc tiếp tục nếu đang pause) |
| `0x01` | Pause |
| `0x02` | Stop |
| `0x03` | Bài kế tiếp |
| `0x04` | Bài trước |

Hết bài thì tự sang bài kế tiếp.

## Chuẩn bị thẻ SD

Định dạng FAT32, chép file WAV vào thư mục gốc với tên khớp mảng `song[]` trong `main/GATT_MP3.c` (`test.wav`, `test1.wav`, ...). File phải là PCM 16 bit stereo:

```bash
ffmpeg -i input.mp3 -ac 2 -ar 44100 -c:a pcm_s16le test.wav
```

## Build và nạp

Yêu cầu ESP-IDF 5.x (phát triển với v5.5.6), bật NimBLE.

```bash
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

## Sử dụng

1. Mở nRF Connect, quét và kết nối `NThanh`.
2. Vào service `0x2026`, characteristic `0x1210`.
3. Ghi byte lệnh dạng hex, ví dụ `00` để phát.

## Hạn chế

- Chỉ hỗ trợ WAV PCM 16 bit stereo, chưa giải mã MP3
- Danh sách bài cố định trong `song[]`
- Chưa notify trạng thái về điện thoại, chưa có điều chỉnh âm lượng

