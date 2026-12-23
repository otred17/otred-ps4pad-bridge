# otred-ps4pad-bridge

حزمة نواة محمولة بلغة **C11** + أداة فحص ويب داكنة دون إنترنت لتحويل حزم يدات **DualSense (PS5)** و**Xbox Bluetooth** إلى حزم **DualShock 4** (USB `0x01` وBT `0x11` مع CRC-32 فعلي).

> **تنبيه تقني مهم:** هذه الحزمة **ليست** ملف `.pkg` للتركيب المباشر على PS4 وليست تعديلاً جاهزاً لنواة البلوتوث في نظام `13.04` (لأن تعديل البلوتوث الداخلي يحتاج عناوين ذاكرة مستخرجة من Dump حقيقي للنظام لتجنب Kernel Panic). بدلاً من ذلك، تمنحك النواة الحقيقية المختبرة والجاهزة للتشغيل على **أندرويد عبر Termux** وللربط لاحقاً بمشروع `Control4Free` أو `SplashDown`.

## محتويات الحزمة
- `src/hid_translator.h` و`src/hid_translator.c`: محرك التحويل الكامل (DualSense USB/BT Ext/BT Min + Xbox BT HID → `CanonicalPad` → DS4 USB 64B / DS4 BT 78B + CRC-32).
- `src/main_cli.c`: أداة سطر أوامر لفك وتحويل أي حزمة Hex (مع وضع `--demo`).
- `tests/test_translator.c`: حزمة اختبارات وحدة شاملة تغطي جميع اليدات والأخطاء وحساب CRC-32.
- `web/controller_tester.html`: صفحة ويب واحدة بالوضع الداكن (تعمل بدون إنترنت وتدعم ريموت التلفاز/D-Pad) تقرأ أي يد متصلة بالجوال عبر Bluetooth أو USB-OTG وتعرض حزمة DualShock 4 الناتجة لحظياً مع وضع محاكاة تجريبية.
- `scripts/termux_setup.sh`: تثبيت `clang` و`make` وتجميع الكود وتشغيل الاختبارات بأمر واحد في Termux.
- `scripts/fetch_refs.sh`: سحب مراجع `Control4Free` و`SplashDown` في `~/ps4_refs` لربط اليد الافتراضية لاحقاً.
- `.github/workflows/build-core.yml`: سير عمل GitHub Actions يختبر البناء على `gcc` و`clang`.
- `docs/ARCHITECTURE_AR.md`: خريطة الربط التقني مع PS4 `13.04` وGoldHEN.

## التشغيل السريع من الجوال (ZArchiver + Termux)
1. فك ضغط `otred-ps4pad-bridge.zip` عبر **ZArchiver** إلى مجلد مثل `/sdcard/Download/otred-ps4pad-bridge`.
2. لاختبار أي يد فوراً بدون كود: افتح `web/controller_tester.html` في متصفح Chrome، أو فعّل زر **محاكاة تجريبية**.
3. لترجمة واختبار محرك C داخل **Termux**:
   ```bash
   cp -r /sdcard/Download/otred-ps4pad-bridge ~/otred-ps4pad-bridge
   cd ~/otred-ps4pad-bridge
   chmod +x scripts/termux_setup.sh scripts/fetch_refs.sh
   ./scripts/termux_setup.sh
   ```
4. لتحويل حزمة Hex مخصصة يدوياً:
   ```bash
   ./build/ps4pad_cli xbox-bt bt "01 00 80 00 80 00 80 00 80 00 00 FF 03 01 01 08"
   ```

## الخطوة التالية للربط مع PS4 13.04
شغّل `./scripts/fetch_refs.sh` داخل Termux، ثم شارك ملفات حقن اليد الافتراضية من `~/ps4_refs` حتى نربط معها `src/hid_translator.c` بدقة وبدون تخمين.
