from flask import Flask, request
import json

app = Flask(__name__)

@app.route('/state', methods=['POST'])
def state():
    data = request.get_json()
    # Pretty-print the entire JSON payload:
    print("=== Received JSON ===")
    print(json.dumps(data, indent=2))
    print("=====================")
    return '', 204

if __name__=='__main__':
    app.run(host='0.0.0.0', port=5000)

# from flask import Flask, request
# import json
# app = Flask(__name__)
#
# @app.route('/state', methods=['POST'])
# def state():
#     data = request.get_json()
#     # Existing idle/moving handling...
#     if 'idle' in data:
#         print("STATE:", "IDLE" if data['idle'] else "MOVING",
#               "at", data['timestamp'], "ms")
#     # New posture handling
#     if 'posture' in data:
#         print("POSTURE:", data['posture'].upper(),
#               "at", data['timestamp'], "ms")
#     # 3) NEW: Print posture-related numbers if present
#     if 'rawPitch' in data:
#         print(f"rawPitch:    {data['rawPitch']}°")
#     if 'rawRoll' in data:
#         print(f"rawRoll:     {data['rawRoll']}°")
#     if 'pitchOffset' in data:
#         print(f"pitchOffset: {data['pitchOffset']}°")
#     if 'rollOffset' in data:
#         print(f"rollOffset:  {data['rollOffset']}°")
#     if 'pitch' in data:
#         print(f"pitch:       {data['pitch']}°")
#     if 'roll' in data:
#         print(f"roll:        {data['roll']}°")
#
#     # Blank line to separate entries
#     print()
#
#     return '', 204
#
# if __name__=='__main__':
#     app.run(host='0.0.0.0', port=5000)

