# Firebase direct-device setup (Spark plan)

HomeWell no longer uses Blynk or Cloud Functions. The ESP32 writes readings directly to Cloud Firestore; the Android app listens to Firestore and creates local Android notifications while open. No Blaze upgrade is required. Alerts are not delivered while the app is closed.

## Firebase Console

1. Register Android package `com.homewell.app` and save `google-services.json` as `app/google-services.json`.
2. Enable Authentication providers **Email/Password** and **Anonymous**. Anonymous auth is for the ESP32 device identity.
3. Create the **Standard** Cloud Firestore database. Keep the project on Spark.

## Device identity and rules

Open `firmware/HomeWellFirebase/HomeWellFirebase.ino` in Arduino IDE. Install the DHT sensor library by Adafruit (and Adafruit Unified Sensor), fill in the Wi-Fi placeholders, and upload it to the ESP32. In Serial Monitor at 115200 baud, copy the line beginning `DEVICE_AUTH_UID=`. Replace `REPLACE_WITH_DEVICE_AUTH_UID` in `firestore.rules` with that UID, then publish the rules in Firestore → Rules. Only this UID may write sensor documents; authenticated app users can read sensor values and their own alert history.

Do not allow public Firestore writes or put an unrestricted service account key in the firmware.

## Firestore data contract

Write `homes/primary` with temperature (number), humidity (number), gas (integer 0–4095), flame (integer 0/1), and `updatedAt` (integer Unix epoch milliseconds from an NTP-synchronized clock). `flame` is 1 when the active-LOW detector indicates flame.

Write `sensorHistory` documents more slowly (for example, once a minute) with the four readings and integer `observedAt` epoch milliseconds. Avoid writing every 2–3 seconds to both collections to conserve Spark quota.

## Limits

The app can detect flame, high MQ-2 raw readings, and stale device updates only while it is open. Push alerts while closed are not supported without a server-side component. HomeWell is an academic prototype, not a certified fire alarm, gas detector, or life-safety system.

## Build

With `app/google-services.json` in place, run `gradlew.bat assembleDebug` on Windows. Output: `app/build/outputs/apk/debug/app-debug.apk`.

