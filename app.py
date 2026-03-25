from flask import Flask, render_template, request, jsonify
from flask_socketio import SocketIO, emit
import json
from datetime import datetime

app = Flask(__name__)
app.config['SECRET_KEY'] = 'your_super_secret_key_123' 
socketio = SocketIO(app, cors_allowed_origins="*", async_mode='threading')

# Global variables for separate counts
entry_count = 0
exit_count = 0
total_inside = 0
reset_reference_entries = 0  # Track what the ESP32 counts were at reset time
reset_reference_exits = 0
is_reset_pending = False     # Track if we're waiting for ESP32 to sync after reset

# API Endpoint to Receive Data from ESP32
@app.route('/api/v1/update-counts', methods=['POST'])
def update_counts():
    global entry_count, exit_count, total_inside, reset_reference_entries, reset_reference_exits, is_reset_pending

    try:
        # Get JSON data from ESP32
        data = request.get_json()
        
        if data and 'entries' in data and 'exits' in data and 'total' in data:
            esp_entries = int(data['entries'])
            esp_exits = int(data['exits'])
            esp_total = int(data['total'])
            
            # If reset is pending, set the reference points and reset display counts
            if is_reset_pending:
                reset_reference_entries = esp_entries
                reset_reference_exits = esp_exits
                entry_count = 0
                exit_count = 0
                total_inside = 0
                is_reset_pending = False
                print("🔄 Reset reference points set from ESP32 data")
            
            # Calculate counts relative to reset reference
            calculated_entries = esp_entries - reset_reference_entries
            calculated_exits = esp_exits - reset_reference_exits
            calculated_total = calculated_entries - calculated_exits
            
            # Update counts (ensure they don't go negative)
            entry_count = max(0, calculated_entries)
            exit_count = max(0, calculated_exits)
            total_inside = max(0, calculated_total) 
            
            print(f"✅ ESP32 raw data - Entries: {esp_entries}, Exits: {esp_exits}")
            print(f"📊 Reset reference - Entries: {reset_reference_entries}, Exits: {reset_reference_exits}")
            print(f"🎯 Final counts - Entries: {entry_count}, Exits: {exit_count}, Total: {total_inside}")

            # Send real-time update to ALL connected clients via WebSocket
            socketio.emit('counts_update', {
                'entries': entry_count,
                'exits': exit_count,
                'total': total_inside,
                'timestamp': datetime.now().strftime('%H:%M:%S')
            })
            
            print(f"📡 WebSocket event 'counts_update' emitted to clients")

            return jsonify({
                "status": "success", 
                "entries": entry_count,
                "exits": exit_count,
                "total": total_inside
            }), 200
        else:
            print("❌ Missing count data in request")
            return jsonify({"status": "error", "message": "Missing count data"}), 400

    except Exception as e:
        print(f"❌ Error processing data: {e}")
        return jsonify({"status": "error", "message": str(e)}), 400

# Endpoint for dashboard to get current counts
@app.route('/api/v1/current-counts', methods=['GET'])
def get_counts():
    return jsonify({
        "entries": entry_count,
        "exits": exit_count, 
        "total": total_inside
    }), 200

# PERMANENT Reset endpoint - tells system to reset on next ESP32 data
@app.route('/api/v1/reset-counts', methods=['POST'])
def reset_counts():
    global is_reset_pending, entry_count, exit_count, total_inside
    
    try:
        # Set reset pending flag - this will trigger reset on next ESP32 data
        is_reset_pending = True
        
        # Immediately set counts to zero for dashboard display
        entry_count = 0
        exit_count = 0
        total_inside = 0
        
        print("🔄 RESET PENDING: System will reset on next ESP32 data")
        
        # Send real-time update to all clients with zeros
        socketio.emit('counts_update', {
            'entries': entry_count,
            'exits': exit_count,
            'total': total_inside,
            'timestamp': datetime.now().strftime('%H:%M:%S')
        })
        
        return jsonify({
            "status": "success",
            "message": "Reset initiated. System will sync with ESP32 on next data update.",
            "entries": entry_count,
            "exits": exit_count,
            "total": total_inside
        }), 200
        
    except Exception as e:
        print(f"❌ Error initiating reset: {e}")
        return jsonify({"status": "error", "message": str(e)}), 400

# Serve the dashboard page
@app.route('/')
def index():
    return render_template('dashboard.html', 
                          initial_total=total_inside,
                          initial_entries=entry_count,
                          initial_exits=exit_count)

# WebSocket event when client connects
@socketio.on('connect')
def handle_connect():
    print('📱 Client connected via WebSocket')
    # Send current counts immediately when client connects
    emit('counts_update', {
        'entries': entry_count,
        'exits': exit_count,
        'total': total_inside,
        'timestamp': datetime.now().strftime('%H:%M:%S')
    })

if __name__ == '__main__':
    print("🚀 Starting Smart Visitor Counter Server...")
    print("📱 Dashboard: http://localhost:5000")
    print("🔌 ESP32 should send to: http://10.243.81.38:5000/api/v1/update-counts")
    print("🔄 Reset endpoint: http://localhost:5000/api/v1/reset-counts")
    print("🔧 Debug mode: ON")
    socketio.run(app, host='0.0.0.0', port=5000, debug=True)