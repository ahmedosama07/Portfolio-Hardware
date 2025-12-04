import React, { useState } from 'react';

function GpioControl({ connected }) {
  const [pins, setPins] = useState([
    { pin: 2, mode: 'output', state: false, name: 'LED/Relay 1' },
    { pin: 15, mode: 'output', state: false, name: 'LED/Relay 2' },
    { pin: 23, mode: 'input', state: false, name: 'Button' },
    { pin: 25, mode: 'input', state: false, name: 'Sensor Input' },
  ]);

  const togglePin = async (index) => {
    const pin = pins[index];
    if (pin.mode !== 'output') return;

    const newState = !pin.state;
    
    try {
      await window.electronAPI.sendSerial({
        cmd: 'gpio_set',
        pin: pin.pin,
        state: newState ? 1 : 0
      });
      
      const newPins = [...pins];
      newPins[index].state = newState;
      setPins(newPins);
    } catch (error) {
      console.error('Failed to set GPIO:', error);
    }
  };

  const readPin = async (index) => {
    const pin = pins[index];
    
    try {
      await window.electronAPI.sendSerial({
        cmd: 'gpio_read',
        pin: pin.pin
      });
    } catch (error) {
      console.error('Failed to read GPIO:', error);
    }
  };

  const addCustomPin = () => {
    const pinNum = prompt('Enter GPIO pin number:');
    if (pinNum) {
      setPins([...pins, {
        pin: parseInt(pinNum),
        mode: 'output',
        state: false,
        name: `GPIO ${pinNum}`
      }]);
    }
  };

  return (
    <div className="gpio-control">
      <h2>GPIO Control</h2>
      
      <div className="gpio-grid">
        {pins.map((pin, index) => (
          <div key={index} className="gpio-card">
            <div className="gpio-header">
              <h3>GPIO {pin.pin}</h3>
              <span className="gpio-name">{pin.name}</span>
            </div>
            
            <div className="gpio-info">
              <span className={`gpio-mode ${pin.mode}`}>
                {pin.mode.toUpperCase()}
              </span>
              <span className={`gpio-state ${pin.state ? 'high' : 'low'}`}>
                {pin.state ? 'HIGH' : 'LOW'}
              </span>
            </div>
            
            {pin.mode === 'output' ? (
              <button 
                onClick={() => togglePin(index)}
                disabled={!connected}
                className={pin.state ? 'btn-on' : 'btn-off'}
              >
                Turn {pin.state ? 'OFF' : 'ON'}
              </button>
            ) : (
              <button 
                onClick={() => readPin(index)}
                disabled={!connected}
              >
                Read State
              </button>
            )}
          </div>
        ))}
      </div>

      <button onClick={addCustomPin} className="btn-add">
        + Add Custom GPIO
      </button>

      <div className="gpio-info-panel">
        <h3>GPIO Information</h3>
        <p><strong>Output pins:</strong> Can be controlled (HIGH/LOW)</p>
        <p><strong>Input pins:</strong> Can be read from device</p>
        <p><strong>Note:</strong> Make sure pins don't conflict with CAN, GPS, I2C, or SPI</p>
      </div>
    </div>
  );
}

export default GpioControl;
