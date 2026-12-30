# Recovery and provenance

The two original ZIP files and two extracted sketches had matching content. The recovered sketch declared timing and motion variables but did not use them to enforce the described sampling schedule or five-second alert. Its loop posted pitch and roll, then delayed two seconds. The recovered Flask files document local logging, fixed-user Firestore upload and an experimental cloud pairing flow.

The internship slides describe a 50 Hz IMU design, 200 ms telemetry interval, 10° threshold and five-second persistent-slouch rule. The final report describes additional sensors, feedback modes, cloud visualization and experimental results. Some details differ across report, slides and code; raw data and final frontend source were not recovered. Neither report claims nor slide measurements are used as validated results for the new code.

The restoration uses accelerometer-based relative tilt and gyro/acceleration motion gating, not a verified complementary filter, ML model or anatomical measurement. It does not implement the external SI1145 sensor or haptic alerts. The original firmware and servers are preserved under archive/2025 with credential placeholders. No private key, lab network address, UID, application paperwork, presentations, transcripts or datasets are included.

A separate tennis swing research note mentioned scripts and CSV datasets that were unavailable. They are outside this posture-monitor project and not reconstructed.

Before any future cloud integration, replace old Firebase credentials through the project administrator and use least-privilege credentials outside the source tree. The old archive is reference code only.
