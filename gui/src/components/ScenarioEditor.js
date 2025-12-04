import React from 'react';

function ScenarioEditor({ scenario, onChange }) {
  const handleMetaChange = (field, value) => {
    onChange({
      ...scenario,
      meta: { ...scenario.meta, [field]: value }
    });
  };

  const addDevice = (type) => {
    const newDevice = {
      id: `${type}_${Date.now()}`,
      type: type,
      config: {}
    };
    
    onChange({
      ...scenario,
      devices: [...scenario.devices, newDevice]
    });
  };

  const removeDevice = (id) => {
    onChange({
      ...scenario,
      devices: scenario.devices.filter(d => d.id !== id)
    });
  };

  return (
    <div className="scenario-editor">
      <h2>Scenario Editor</h2>
      
      <div className="section">
        <h3>Metadata</h3>
        <div className="form-group">
          <label>Name:</label>
          <input 
            type="text"
            value={scenario.meta.name}
            onChange={(e) => handleMetaChange('name', e.target.value)}
          />
        </div>
        
        <div className="form-group">
          <label>Author:</label>
          <input 
            type="text"
            value={scenario.meta.author}
            onChange={(e) => handleMetaChange('author', e.target.value)}
          />
        </div>
        
        <div className="form-group">
          <label>Description:</label>
          <textarea 
            value={scenario.meta.description}
            onChange={(e) => handleMetaChange('description', e.target.value)}
            rows="3"
          />
        </div>
      </div>

      <div className="section">
        <h3>Devices</h3>
        <div className="device-buttons">
          <button onClick={() => addDevice('twai')}>+ CAN/TWAI</button>
          <button onClick={() => addDevice('gps_uart')}>+ GPS UART</button>
          <button onClick={() => addDevice('imu_i2c')}>+ IMU I2C</button>
          <button onClick={() => addDevice('gpio')}>+ GPIO</button>
        </div>

        <div className="device-list">
          {scenario.devices.map(device => (
            <div key={device.id} className="device-item">
              <span className="device-type">{device.type}</span>
              <span className="device-id">{device.id}</span>
              <button onClick={() => removeDevice(device.id)}>Remove</button>
            </div>
          ))}
        </div>
      </div>

      <div className="section">
        <h3>JSON Preview</h3>
        <pre className="json-preview">
          {JSON.stringify(scenario, null, 2)}
        </pre>
      </div>
    </div>
  );
}

export default ScenarioEditor;
