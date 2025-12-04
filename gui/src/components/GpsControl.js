import React, { useState, useEffect, useRef } from 'react';
import GpsEmulator from '../devices/GpsEmulator';

function GpsControl({ connected }) {
  const gpsEmulatorRef = useRef(null);
  const [isRunning, setIsRunning] = useState(false);
  const [position, setPosition] = useState({
    latitude: 30.0444,
    longitude: 31.2357,
    altitude: 100.0,
    speed: 0.0,
    course: 0.0
  });
  const [updateRate, setUpdateRate] = useState(1000);
  const [satellites, setSatellites] = useState({
    count: 8,
    hdop: 1.2
  });
  const [lastSentences, setLastSentences] = useState([]);

  // Initialize GPS emulator
  useEffect(() => {
    gpsEmulatorRef.current = new GpsEmulator();
    return () => {
      if (gpsEmulatorRef.current) {
        gpsEmulatorRef.current.stop();
      }
    };
  }, []);

  // Send NMEA sentences to ESP32
  const sendNmeaSentences = async (sentences) => {
    if (!connected || !window.electronAPI) return;

    try {
      // Send each sentence separately
      for (const sentence of sentences) {
        await window.electronAPI.sendSerial({
          cmd: 'gps_proxy_send',
          nmea: sentence + '\r\n'
        });
      }
      
      // Update display
      setLastSentences(sentences);
    } catch (error) {
      console.error('Failed to send NMEA sentences:', error);
    }
  };

  // Start GPS emulation
  const handleStart = () => {
    if (!gpsEmulatorRef.current || !connected) return;

    const emulator = gpsEmulatorRef.current;
    
    // Update emulator settings
    emulator.setPosition(
      position.latitude,
      position.longitude,
      position.speed,
      position.course,
      position.altitude
    );
    emulator.setSatellites(satellites.count, satellites.hdop);
    emulator.setUpdateRate(updateRate);

    // Start emulation
    emulator.start((sentences) => {
      sendNmeaSentences(sentences);
    });

    setIsRunning(true);
  };

  // Stop GPS emulation
  const handleStop = () => {
    if (gpsEmulatorRef.current) {
      gpsEmulatorRef.current.stop();
    }
    setIsRunning(false);
  };

  // Send single update
  const handleSendOnce = () => {
    if (!gpsEmulatorRef.current || !connected) return;

    const emulator = gpsEmulatorRef.current;
    emulator.setPosition(
      position.latitude,
      position.longitude,
      position.speed,
      position.course,
      position.altitude
    );
    emulator.setSatellites(satellites.count, satellites.hdop);

    const sentences = emulator.generateAllSentences();
    sendNmeaSentences(sentences);
  };

  // Preset locations
  const presets = [
    { name: 'Cairo', lat: 30.0444, lon: 31.2357 },
    { name: 'Paris', lat: 48.8566, lon: 2.3522 },
    { name: 'London', lat: 51.5074, lon: -0.1278 },
    { name: 'New York', lat: 40.7128, lon: -74.0060 },
    { name: 'Tokyo', lat: 35.6762, lon: 139.6503 }
  ];

  const applyPreset = (preset) => {
    setPosition(prev => ({
      ...prev,
      latitude: preset.lat,
      longitude: preset.lon
    }));
  };

  return (
    <div className="gps-control">
      <h3>📡 GPS Emulator (TinyGPS++ Compatible)</h3>
      
      <div className="gps-status">
        <span className={`status-indicator ${isRunning ? 'running' : 'stopped'}`}>
          {isRunning ? '🟢 Running' : '🔴 Stopped'}
        </span>
        <span className="update-rate">Update: {updateRate}ms</span>
      </div>

      {/* Position Controls */}
      <div className="control-section">
        <h4>Position</h4>
        <div className="form-group">
          <label>Latitude:</label>
          <input 
            type="number"
            value={position.latitude}
            onChange={(e) => setPosition({...position, latitude: parseFloat(e.target.value) || 0})}
            step="0.000001"
            disabled={isRunning}
          />
          <span className="unit">°</span>
        </div>

        <div className="form-group">
          <label>Longitude:</label>
          <input 
            type="number"
            value={position.longitude}
            onChange={(e) => setPosition({...position, longitude: parseFloat(e.target.value) || 0})}
            step="0.000001"
            disabled={isRunning}
          />
          <span className="unit">°</span>
        </div>

        <div className="form-group">
          <label>Altitude:</label>
          <input 
            type="number"
            value={position.altitude}
            onChange={(e) => setPosition({...position, altitude: parseFloat(e.target.value) || 0})}
            step="1"
            disabled={isRunning}
          />
          <span className="unit">m</span>
        </div>
      </div>

      {/* Speed & Course */}
      <div className="control-section">
        <h4>Motion</h4>
        <div className="form-group">
          <label>Speed:</label>
          <input 
            type="number"
            value={position.speed}
            onChange={(e) => setPosition({...position, speed: parseFloat(e.target.value) || 0})}
            step="0.1"
            min="0"
            disabled={isRunning}
          />
          <span className="unit">m/s ({(position.speed * 3.6).toFixed(1)} km/h)</span>
        </div>

        <div className="form-group">
          <label>Course:</label>
          <input 
            type="number"
            value={position.course}
            onChange={(e) => setPosition({...position, course: parseFloat(e.target.value) || 0})}
            step="1"
            min="0"
            max="360"
            disabled={isRunning}
          />
          <span className="unit">°</span>
        </div>
      </div>

      {/* Satellite Info */}
      <div className="control-section">
        <h4>Satellite Info</h4>
        <div className="form-group">
          <label>Satellites:</label>
          <input 
            type="number"
            value={satellites.count}
            onChange={(e) => setSatellites({...satellites, count: parseInt(e.target.value) || 0})}
            min="0"
            max="12"
            disabled={isRunning}
          />
        </div>

        <div className="form-group">
          <label>HDOP:</label>
          <input 
            type="number"
            value={satellites.hdop}
            onChange={(e) => setSatellites({...satellites, hdop: parseFloat(e.target.value) || 1.0})}
            step="0.1"
            min="0"
            disabled={isRunning}
          />
        </div>
      </div>

      {/* Update Rate */}
      <div className="control-section">
        <h4>Update Rate</h4>
        <div className="form-group">
          <input 
            type="range"
            value={updateRate}
            onChange={(e) => setUpdateRate(parseInt(e.target.value))}
            min="100"
            max="5000"
            step="100"
            disabled={isRunning}
          />
          <span>{updateRate} ms</span>
        </div>
      </div>

      {/* Control Buttons */}
      <div className="button-group">
        <button 
          onClick={handleStart} 
          disabled={!connected || isRunning}
          className="btn-primary"
        >
          ▶️ Start
        </button>
        <button 
          onClick={handleStop} 
          disabled={!connected || !isRunning}
          className="btn-danger"
        >
          ⏹️ Stop
        </button>
        <button 
          onClick={handleSendOnce} 
          disabled={!connected || isRunning}
          className="btn-secondary"
        >
          📤 Send Once
        </button>
      </div>

      {/* Presets */}
      <div className="presets">
        <h4>Quick Locations</h4>
        <div className="preset-buttons">
          {presets.map((preset, idx) => (
            <button 
              key={idx}
              onClick={() => applyPreset(preset)}
              disabled={isRunning}
              className="preset-btn"
            >
              {preset.name}
            </button>
          ))}
        </div>
      </div>

      {/* Last Sentences Display */}
      {lastSentences.length > 0 && (
        <div className="nmea-display">
          <h4>Last NMEA Sentences</h4>
          <div className="nmea-sentences">
            {lastSentences.map((sentence, idx) => (
              <div key={idx} className="nmea-sentence">{sentence}</div>
            ))}
          </div>
        </div>
      )}
    </div>
  );
}

export default GpsControl;