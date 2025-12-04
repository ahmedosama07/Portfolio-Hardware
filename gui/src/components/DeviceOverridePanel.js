import React, { useState, useEffect } from 'react';

function DeviceOverridePanel({ 
  connected, 
  overrideStates, 
  onOverrideChange,
  gpsData,
  onGpsDataChange,
  imuData, 
  onImuDataChange 
}) {

  const [activeDevice, setActiveDevice] = useState('gps');


  // Handle mode change
  const handleModeChange = (device, newMode) => {
    let data = null;
    
    if (newMode !== 'disabled') {
      if (device === 'gps') {
        data = gpsData;
      } else if (device === 'imu') {
        data = imuData;
      }
    }

    onOverrideChange(device, newMode, data);
  };

  const [overrideStatus, setOverrideStatus] = useState({
  gps: { active: false, data: null },
  imu: { active: false, data: null }
});

useEffect(() => {
  if (!window.electronAPI) return;

  const handleSerialData = (data) => {
    if (data.type === 'override_status') {
      setOverrideStatus({
        gps: { 
          active: data.gps?.enabled || false, 
          data: data.gps 
        },
        imu: { 
          active: data.imu?.enabled || false, 
          data: data.imu 
        }
      });
    }
  };

  window.electronAPI.onSerialData(handleSerialData);

  return () => {
    // Clean up if needed
  };
}, []);


  // Handle parameter changes
  const handleGpsDataChange = (newData) => {
    onGpsDataChange(newData);
    
    // If GPS override is active, send update immediately
    if (overrideStates.gps.mode !== 'disabled' && overrideStates.gps.mode !== 'scenario') {
      onOverrideChange('gps', overrideStates.gps.mode, newData);
    }
  };

  const handleImuDataChange = (newData) => {
    onImuDataChange(newData);
    
    // If IMU override is active, send update immediately
    if (overrideStates.imu.mode !== 'disabled' && overrideStates.imu.mode !== 'scenario') {
      onOverrideChange('imu', overrideStates.imu.mode, newData);
    }
  };

  const verifyOverride = async (device) => {
  if (!connected || !window.electronAPI) return;
  
  try {
    // Send command to get override status
    const response = await window.electronAPI.sendSerial({
      cmd: 'get_override_status'
    });
    
    // The response will come through the serial data handler
    // We'll handle it in App.js
    console.log(`Verification request sent for ${device}`);
  } catch (error) {
    console.error('Failed to verify override:', error);
  }
};

  const getModeColor = (mode) => {
    switch (mode) {
      case 'disabled': return '#6c757d';
      case 'manual': return '#0d6efd';
      case 'scenario': return '#198754';
      case 'auto': return '#ffc107';
      default: return '#6c757d';
    }
  };

  const getModeText = (mode) => {
    switch (mode) {
      case 'disabled': return 'Disabled';
      case 'manual': return 'Manual';
      case 'scenario': return 'Scenario';
      case 'auto': return 'Auto';
      default: return 'Unknown';
    }
  };

  return (
    <div className="device-override-panel">
      <h2>Device Override Control</h2>

      {/* Device Selection Tabs */}
      <div className="device-tabs">
        <button 
          className={activeDevice === 'gps' ? 'active' : ''}
          onClick={() => setActiveDevice('gps')}
        >
          📍 GPS Override
        </button>
        <button 
          className={activeDevice === 'imu' ? 'active' : ''}
          onClick={() => setActiveDevice('imu')}
        >
          🧭 IMU Override
        </button>
        <button 
          className={activeDevice === 'sd' ? 'active' : ''}
          onClick={() => setActiveDevice('sd')}
          disabled
        >
          💾 SD Override
        </button>
      </div>

      {/* Mode Selector */}
      <div className="mode-selector">
        <h4>Override Mode</h4>
        <div className="mode-buttons">
          {['disabled', 'manual', 'scenario', 'auto'].map(mode => (
            <button
              key={mode}
              className={`mode-btn ${overrideStates[activeDevice].mode === mode ? 'active' : ''}`}
              onClick={() => handleModeChange(activeDevice, mode)}
              disabled={!connected}
              style={{
                backgroundColor: overrideStates[activeDevice].mode === mode ? getModeColor(mode) : '',
                color: overrideStates[activeDevice].mode === mode ? 'white' : ''
              }}
            >
              {getModeText(mode)}
            </button>
          ))}
        </div>

        <div className="verification-section">
  <h4>Verification</h4>
  <div className="verification-buttons">
    <button 
      onClick={() => verifyOverride('gps')}
      disabled={!connected}
    >
      Verify GPS Override
    </button>
    <button 
      onClick={() => verifyOverride('imu')}
      disabled={!connected}
    >
      Verify IMU Override
    </button>
  </div>
  <div className="verification-info">
    <p><strong>Verification will:</strong></p>
    <ol>
      <li>Send command to ESP32 to check override status</li>
      <li>ESP32 will respond with current override configuration</li>
      <li>Response will appear in terminal/logs</li>
    </ol>
  </div>
</div>

<div className="real-time-status">
  <h4>Real-time Status</h4>
  <div className="status-grid">
    <div className="status-item">
      <strong>GPS:</strong>
      <span className={`status-indicator ${overrideStatus.gps.active ? 'active' : 'inactive'}`}>
        {overrideStatus.gps.active ? 'ACTIVE' : 'INACTIVE'}
      </span>
      {overrideStatus.gps.data && (
        <div className="status-data">
          {overrideStatus.gps.data.latitude.toFixed(6)}, {overrideStatus.gps.data.longitude.toFixed(6)}
        </div>
      )}
    </div>
    <div className="status-item">
      <strong>IMU:</strong>
      <span className={`status-indicator ${overrideStatus.imu.active ? 'active' : 'inactive'}`}>
        {overrideStatus.imu.active ? 'ACTIVE' : 'INACTIVE'}
      </span>
      {overrideStatus.imu.data && (
        <div className="status-data">
          ax: {overrideStatus.imu.data.accel_x.toFixed(2)}
        </div>
      )}
    </div>
  </div>
</div>

        <div className="mode-info">
          <span 
            className="status-indicator"
            style={{ backgroundColor: getModeColor(overrideStates[activeDevice].mode) }}
          ></span>
          Current: {getModeText(overrideStates[activeDevice].mode)}
          {overrideStates[activeDevice].enabled && (
            <span className="status-active"> ● ACTIVE</span>
          )}
        </div>
      </div>

      {/* GPS Override Controls */}
      {activeDevice === 'gps' && overrideStates.gps.mode !== 'disabled' && (
        <div className="device-controls gps-controls">
          <h4>GPS Parameters</h4>
          
          <div className="form-row">
            <div className="form-group">
              <label>Latitude:</label>
              <input
                type="number"
                value={gpsData.latitude}
                onChange={(e) => handleGpsDataChange({...gpsData, latitude: parseFloat(e.target.value)})}
                step="0.000001"
                disabled={!connected || overrideStates.gps.mode === 'scenario'}
              />
            </div>
            <div className="form-group">
              <label>Longitude:</label>
              <input
                type="number"
                value={gpsData.longitude}
                onChange={(e) => handleGpsDataChange({...gpsData, longitude: parseFloat(e.target.value)})}
                step="0.000001"
                disabled={!connected || overrideStates.gps.mode === 'scenario'}
              />
            </div>
          </div>

          <div className="form-row">
            <div className="form-group">
              <label>Speed (m/s):</label>
              <input
                type="number"
                value={gpsData.speed}
                onChange={(e) => handleGpsDataChange({...gpsData, speed: parseFloat(e.target.value)})}
                step="0.1"
                min="0"
                max="100"
                disabled={!connected || overrideStates.gps.mode === 'scenario'}
              />
              <span className="unit">= {(gpsData.speed * 3.6).toFixed(1)} km/h</span>
            </div>
            <div className="form-group">
              <label>Satellites:</label>
              <input
                type="number"
                value={gpsData.satellites}
                onChange={(e) => handleGpsDataChange({...gpsData, satellites: parseInt(e.target.value)})}
                min="4"
                max="12"
                disabled={!connected || overrideStates.gps.mode === 'scenario'}
              />
            </div>
          </div>

          <div className="form-group">
            <label>HDOP:</label>
            <input
              type="number"
              value={gpsData.hdop}
              onChange={(e) => handleGpsDataChange({...gpsData, hdop: parseFloat(e.target.value)})}
              step="0.1"
              min="0.5"
              max="10.0"
              disabled={!connected || overrideStates.gps.mode === 'scenario'}
            />
            <span className="unit">(Lower is better)</span>
          </div>

          <div className="quick-locations">
            <h5>Quick Locations:</h5>
            <div className="location-buttons">
              <button onClick={() => handleGpsDataChange({...gpsData, latitude: 48.8566, longitude: 2.3522})}>Paris</button>
              <button onClick={() => handleGpsDataChange({...gpsData, latitude: 51.5074, longitude: -0.1278})}>London</button>
              <button onClick={() => handleGpsDataChange({...gpsData, latitude: 40.7128, longitude: -74.0060})}>New York</button>
              <button onClick={() => handleGpsDataChange({...gpsData, latitude: 35.6762, longitude: 139.6503})}>Tokyo</button>
            </div>
          </div>
        </div>
      )}

      {/* IMU Override Controls */}
      {activeDevice === 'imu' && overrideStates.imu.mode !== 'disabled' && (
        <div className="device-controls imu-controls">
          <h4>IMU Parameters</h4>
          
          <div className="form-row">
            <div className="form-group">
              <label>Accel X (m/s²):</label>
              <input
                type="number"
                value={imuData.accel_x}
                onChange={(e) => handleImuDataChange({...imuData, accel_x: parseFloat(e.target.value)})}
                step="0.1"
                disabled={!connected || overrideStates.imu.mode === 'scenario'}
              />
            </div>
            <div className="form-group">
              <label>Accel Y (m/s²):</label>
              <input
                type="number"
                value={imuData.accel_y}
                onChange={(e) => handleImuDataChange({...imuData, accel_y: parseFloat(e.target.value)})}
                step="0.1"
                disabled={!connected || overrideStates.imu.mode === 'scenario'}
              />
            </div>
            <div className="form-group">
              <label>Accel Z (m/s²):</label>
              <input
                type="number"
                value={imuData.accel_z}
                onChange={(e) => handleImuDataChange({...imuData, accel_z: parseFloat(e.target.value)})}
                step="0.1"
                disabled={!connected || overrideStates.imu.mode === 'scenario'}
              />
            </div>
          </div>

          <div className="form-row">
            <div className="form-group">
              <label>Gyro X (°/s):</label>
              <input
                type="number"
                value={imuData.gyro_x}
                onChange={(e) => handleImuDataChange({...imuData, gyro_x: parseFloat(e.target.value)})}
                step="0.1"
                disabled={!connected || overrideStates.imu.mode === 'scenario'}
              />
            </div>
            <div className="form-group">
              <label>Gyro Y (°/s):</label>
              <input
                type="number"
                value={imuData.gyro_y}
                onChange={(e) => handleImuDataChange({...imuData, gyro_y: parseFloat(e.target.value)})}
                step="0.1"
                disabled={!connected || overrideStates.imu.mode === 'scenario'}
              />
            </div>
            <div className="form-group">
              <label>Gyro Z (°/s):</label>
              <input
                type="number"
                value={imuData.gyro_z}
                onChange={(e) => handleImuDataChange({...imuData, gyro_z: parseFloat(e.target.value)})}
                step="0.1"
                disabled={!connected || overrideStates.imu.mode === 'scenario'}
              />
            </div>
          </div>

          <div className="form-group">
            <label>Temperature (°C):</label>
            <input
              type="number"
              value={imuData.temperature}
              onChange={(e) => handleImuDataChange({...imuData, temperature: parseFloat(e.target.value)})}
              step="0.1"
              min="-40"
              max="85"
              disabled={!connected || overrideStates.imu.mode === 'scenario'}
            />
          </div>

          <div className="quick-presets">
            <h5>Quick Presets:</h5>
            <div className="preset-buttons">
              <button onClick={() => handleImuDataChange({...imuData, accel_x: 0, accel_y: 0, accel_z: 9.81})}>Level</button>
              <button onClick={() => handleImuDataChange({...imuData, accel_x: 9.81, accel_y: 0, accel_z: 0})}>Tilt X</button>
              <button onClick={() => handleImuDataChange({...imuData, accel_x: 0, accel_y: 9.81, accel_z: 0})}>Tilt Y</button>
              <button onClick={() => handleImuDataChange({...imuData, gyro_x: 90, gyro_y: 0, gyro_z: 0})}>Rotate X</button>
            </div>
          </div>
        </div>
      )}

      {/* SD Override Controls (Placeholder) */}
      {activeDevice === 'sd' && (
        <div className="device-controls sd-controls">
          <h4>SD Card Override</h4>
          <p>SD card override functionality is planned for future implementation.</p>
          <div className="info-box">
            <strong>Planned Features:</strong>
            <ul>
              <li>Virtual file system emulation</li>
              <li>File content override</li>
              <li>Directory structure simulation</li>
              <li>Read/write operation interception</li>
            </ul>
          </div>
        </div>
      )}

      {/* Status Information */}
      <div className="override-info">
        <h4>Override Information</h4>
        <div className="info-grid">
          <div className="info-item">
            <strong>Disabled:</strong> Use device's internal data
          </div>
          <div className="info-item">
            <strong>Manual:</strong> Use values from GUI controls
          </div>
          <div className="info-item">
            <strong>Scenario:</strong> Use values from active scenario
          </div>
          <div className="info-item">
            <strong>Auto:</strong> Use algorithm-generated values
          </div>
        </div>
      </div>
    </div>
  );
}

export default DeviceOverridePanel;