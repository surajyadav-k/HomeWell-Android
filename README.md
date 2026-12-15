# HomeWell

Kotlin/Jetpack Compose Android client for the ESP32 home-monitoring prototype. Readings flow directly from the ESP32 to Firebase Cloud Firestore; Blynk and scheduled Cloud Functions are removed.

- `app/`: Compose UI, Firebase email/password authentication, Firestore listeners, DataStore preferences, local alerts while the app is open.
- `firestore.rules`: restrict sensor writes to the dedicated Firebase anonymous-auth device UID.
- `FIREBASE_SETUP.md`: Spark-plan Firebase and ESP32 setup.
- `outputs/HomeWell-debug.apk`: debug APK; add your Firebase config and rebuild to connect it.

The Blynk-free ESP32 firmware is in `firmware/HomeWellFirebase/HomeWellFirebase.ino`. It keeps the local web dashboard and writes readings to Firestore. Set the Wi-Fi placeholders, upload it, and replace the Firestore device UID placeholder with the UID printed in Serial Monitor. Without a server, alerts are detected only while the app is open.

Build with Android Studio or `gradlew.bat assembleDebug` after placing `google-services.json` at `app/google-services.json`. That private file is gitignored.

