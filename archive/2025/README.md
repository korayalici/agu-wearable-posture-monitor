# Recovered 2025 internship source (archival)

The Arduino sketch and three Python servers are the recovered July 2025 files. The only deliberate source changes here are replacement of lab network credentials, server address and Firebase user ID with placeholders. Line endings may differ. The Firebase private key, original ZIPs, personal documents and original research presentations are excluded.

These are historical alternatives, not components to run together. The sketch communicates with `app.py` for Firestore pairing; `server.py` is a fixed-user variant and `python_server.py` is a local receiver. The historical backend uses Flask and Firebase Admin, and expects externally provisioned Firebase credentials. The original web dashboard is unavailable. Do not expose the archival servers to the internet; their original unauthenticated design is retained only for provenance.
