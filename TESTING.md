# Release verification

All host test groups passed after the author and version updates. Native 3DS compilation and final on-device smoke testing remain pending.

```text
PASS: discovery bytes, all 257 frame lengths, escaping, checksum, bounds and pixel order
PASS simulated clean transfer: 113 packets, two exact records, 121 RX reaps
PASS simulated loss / split bursts / checksum retry: 113 packets, two exact records, 125 RX reaps
PASS persistent frame-zero timeout: bounded retries, no data committed
PASS duplicate payload with changed header, missing PNG regenerated, original preserved
PASS automatic legacy photo recovery and repeat startup preservation
PASS replay of run015 partial and full discovery replies
PASS host framebuffer drawing, touch hitboxes, gallery controls / exit and capture session numbering
PASS normal download creates no disk log or incomplete capture
PASS persistent settings, PNG-only exact pixels, PNG-only duplicates, optional original recovery and disk logs
PASS two lossless PNG exports, independent CRC/DEFLATE/dimension and pixel validation
```
