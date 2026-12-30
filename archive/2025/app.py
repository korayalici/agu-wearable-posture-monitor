#app.py

from flask import Flask, request, jsonify
import json
import firebase_admin
from firebase_admin import credentials, firestore
import time
import random
import string
import threading

# --- Firebase Initialization ---
try:
    cred = credentials.Certificate("serviceAccountKey.json")
    firebase_admin.initialize_app(cred)
    db = firestore.client()
    print("Successfully connected to Firebase.")
except Exception as e:
    print(f"!!! Could not connect to Firebase: {e}")
    exit()

app = Flask(__name__)

# --- Global variables to store the state ---
# This will hold the 6-digit code the device displays.
pairing_code = "".join(random.choices(string.ascii_uppercase + string.digits, k=6))
# This will hold the user's UID once paired.
paired_user_id = None


# ------------------------------------------

def add_posture_reading(user_id, pitch_value, roll_value):
    """Adds a new posture reading document to Firestore."""
    if not user_id:
        print("Device not paired yet. Skipping data upload.")
        return False

    collection_ref = db.collection('postureReadings')
    posture_data = {
        'uid': user_id,
        'pitch': float(pitch_value),
        'roll': float(roll_value),
        'timestamp': firestore.SERVER_TIMESTAMP
    }
    try:
        collection_ref.add(posture_data)
        print(f"Sent to Firestore: UID: {user_id}, Pitch: {pitch_value}, Roll: {roll_value}")
        return True
    except Exception as e:
        print(f"!!! Firestore Error: {e}")
        return False


# --- NEW: Function to listen for pairing in the background ---
def listen_for_pairing():
    global paired_user_id

    print(f"\n==============\nPAIRING CODE: {pairing_code}\n==============")
    print("Display this code on your device and enter it in the web app.")
    print("Listening for pairing confirmation from Firestore...")

    # Query the 'devicePairing' collection
    pairings_ref = db.collection('devicePairing')

    while paired_user_id is None:
        try:
            # Check for a document with the matching pairingCode
            docs = pairings_ref.where('pairingCode', '==', pairing_code).limit(1).stream()

            for doc in docs:
                pairing_data = doc.to_dict()
                uid = pairing_data.get('uid')
                if uid:
                    paired_user_id = uid
                    print(f"\n*** DEVICE PAIRED SUCCESSFULLY TO USER: {paired_user_id} ***\n")
                    # Optional: Delete the pairing document after use
                    doc.reference.delete()
                    return  # Exit the listening loop
        except Exception as e:
            print(f"Error while listening for pairing: {e}")

        # Wait for a few seconds before checking again
        time.sleep(5)


# --- Your original '/state' endpoint ---
@app.route('/state', methods=['POST'])
def state():
    # If not paired, we don't process data.
    if not paired_user_id:
        print("Device is not paired. Ignoring incoming data.")
        return jsonify({"status": "not_paired", "pairing_code": pairing_code}), 200

    data = request.get_json()
    pitch = data.get('pitch')
    roll = data.get('roll')

    if pitch is not None and roll is not None:
        add_posture_reading(paired_user_id, pitch, roll)
    else:
        print("!!! Warning: 'pitch' or 'roll' not found in the received JSON.")

    return '', 204


if __name__ == '__main__':
    # Start the pairing listener in a separate thread so it doesn't block the web server
    pairing_thread = threading.Thread(target=listen_for_pairing)
    pairing_thread.daemon = True
    pairing_thread.start()

    # Run the Flask server
    app.run(host='0.0.0.0', port=5000)