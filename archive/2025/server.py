# Your combined Python/Flask server file (e.g., app.py)

from flask import Flask, request, jsonify
import json
import firebase_admin
from firebase_admin import credentials, firestore

# --- NEW: Firebase Initialization ---
# Make sure 'serviceAccountKey.json' is in the same directory as this script.
try:
    cred = credentials.Certificate("serviceAccountKey.json")
    firebase_admin.initialize_app(cred)
    db = firestore.client()
    print("Successfully connected to Firebase.")
except Exception as e:
    print(f"!!! Could not connect to Firebase: {e}")
    # You might want to exit the script if Firebase connection fails
    # exit()
# ------------------------------------

# --- NEW: User ID Configuration ---
# IMPORTANT: You must replace this with the UID you copy from the app's settings page.
CONFIGURED_USER_ID = "REPLACE_WITH_YOUR_COPIED_USER_ID"
# ------------------------------------


app = Flask(__name__)


# --- NEW: Function to send data to Firestore ---
def add_posture_reading(user_id, pitch_value, roll_value):
    """
    Adds a new posture reading document to the 'postureReadings' collection in Firestore.
    """
    if not user_id or user_id == "REPLACE_WITH_YOUR_COPIED_USER_ID":
        print(
            "!!! ERROR: CONFIGURED_USER_ID is not set. Please set it to your user's UID from the app's settings page.")
        return False

    collection_ref = db.collection('postureReadings')
    posture_data = {
        'uid': user_id,
        'pitch': float(pitch_value),  # Ensure values are floats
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


# -----------------------------------------------


# --- MODIFIED: Your original '/state' endpoint ---
@app.route('/state', methods=['POST'])
def state():
    data = request.get_json()

    # 1. Print the data (just like your original code)
    print("\n=== Received JSON from device ===")
    print(json.dumps(data, indent=2))
    print("================================")

    # 2. Extract pitch and roll from the JSON payload
    #    You might need to adjust these keys based on what your device actually sends.
    pitch = data.get('pitch')
    roll = data.get('roll')

    if pitch is not None and roll is not None:
        # 3. Call the function to send data to Firestore
        add_posture_reading(CONFIGURED_USER_ID, pitch, roll)
    else:
        print("!!! Warning: 'pitch' or 'roll' not found in the received JSON.")

    return '', 204  # Your original success response


if __name__ == '__main__':
    app.run(host='0.0.0.0', port=5000)






# # --- Example Usage ---
# # You would call this function from your Flask route handler
# # when you receive data from your posture monitor.
#
# # You need a way to get the logged-in user's UID from the web app.
# # For now, you can hardcode it for testing with a real UID from Firebase Auth.
# test_user_uid = "REPLACE_WITH_YOUR_COPIED_USER_ID"
# test_pitch = 12.5
# test_roll = -3.8
#
# add_posture_reading(test_user_uid, test_pitch, test_roll)