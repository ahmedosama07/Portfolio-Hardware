import React, { useState, useEffect } from 'react';
import './App.css';
import ConnectionPanel from './components/ConnectionPanel';
import ScenarioEditor from './components/ScenarioEditor';
import MapEditor from './components/MapEditor';
import ImuWidget from './components/ImuWidget';
import CanViewer from './components/CanViewer';
import GpsControl from './components/GpsControl';
import GpioControl from './components/GpioControl';
import SdEmulator from './components/SdEmulator';

function App() {
  const [connected, setConnected] = useState(false);
  const [deviceStatus, setDeviceStatus] = useState(null);
  const [activeTab, setActiveTab] = useState('scenario');
  const [canMessages, setCanMessages] = useState([]);
  const [scenario, setScenario] = useState({
    version: '1.0',
    meta: { name: 'New Scenario', author: '', description: '' },
    devices: [],
    events: []
  });

  useEffect(() => {
    if (window.electronAPI) {
      window.electronAPI.onSerialData((data) => {
        console.log('Received from device:', data);

        if (data.type === 'twai_rx') {
          setCanMessages(prev => [...prev.slice(-99), data]);
        } else if (data.status === 'ok' || data.version || data.free_heap) {
          setDeviceStatus(data);
        }
      });

      window.electronAPI.onSerialError((error) => {
        console.error('Serial error:', error);
      });
    }
  }, []);

  const handleConnect = async (port, baudRate) => {
    try {
      const result = await window.electronAPI.connectSerial(port, baudRate);
      if (result.success) {
        setConnected(true);
        setTimeout(async () => {
          await window.electronAPI.sendSerial({ cmd: 'get_status' });
        }, 1000);
      }
    } catch (error) {
      console.error('Connection failed:', error);
      alert('Failed to connect: ' + error.message);
    }
  };

  const handleDisconnect = async () => {
    await window.electronAPI.disconnectSerial();
    setConnected(false);
    setDeviceStatus(null);
  };

  const handleLoadScenario = async () => {
    try {
      await window.electronAPI.sendSerial({
        cmd: 'load_scenario',
        data: scenario
      });
      alert('Scenario loaded successfully');
    } catch (error) {
      alert('Failed to load scenario: ' + error.message);
    }
  };

  const handleStartScenario = async () => {
    try {
      await window.electronAPI.sendSerial({ cmd: 'start_scenario' });
      alert('Scenario started');
    } catch (error) {
      alert('Failed to start scenario: ' + error.message);
    }
  };

  const handleStopScenario = async () => {
    try {
      await window.electronAPI.sendSerial({ cmd: 'stop_scenario' });
      alert('Scenario stopped');
    } catch (error) {
      alert('Failed to stop scenario: ' + error.message);
    }
  };

  const handleSendCanFrame = async (id, data) => {
    try {
      await window.electronAPI.sendSerial({
        cmd: 'twai_send',
        id: parseInt(id, 16),
        data: data
      });
    } catch (error) {
      console.error('Failed to send CAN frame:', error);
    }
  };

  const handleImuUpdate = async (data) => {
    try {
      await window.electronAPI.sendSerial({
        cmd: 'imu_set_orientation',
        ...data
      });
    } catch (error) {
      console.error('Failed to update IMU:', error);
    }
  };

  return (
    <div className="App">
      <header className="App-header">
        <h1>ESP32 HIL/Emulator</h1>
        <div className="header-status">
          {connected ? (
            <span className="status-connected">● Connected</span>
          ) : (
            <span className="status-disconnected">○ Disconnected</span>
          )}
          {deviceStatus && deviceStatus.free_heap && (
            <span className="device-info">
              {deviceStatus.version && `v${deviceStatus.version} | `}
              {(deviceStatus.free_heap / 1024).toFixed(1)}KB free
            </span>
          )}
        </div>
      </header>

      <div className="main-container">
        <aside className="sidebar">
          <ConnectionPanel
            connected={connected}
            onConnect={handleConnect}
            onDisconnect={handleDisconnect}
          />

          <div className="scenario-controls">
            <h3>Scenario Control</h3>
            <button onClick={handleLoadScenario} disabled={!connected}>
              Load Scenario
            </button>
            <button onClick={handleStartScenario} disabled={!connected}>
              Start
            </button>
            <button onClick={handleStopScenario} disabled={!connected}>
              Stop
            </button>
          </div>

          <div className="tab-selector">
            <button
              className={activeTab === 'scenario' ? 'active' : ''}
              onClick={() => setActiveTab('scenario')}
            >
              Scenario
            </button>
            <button
              className={activeTab === 'map' ? 'active' : ''}
              onClick={() => setActiveTab('map')}
            >
              Map/GPS
            </button>
            <button
              className={activeTab === 'imu' ? 'active' : ''}
              onClick={() => setActiveTab('imu')}
            >
              IMU
            </button>
            <button
              className={activeTab === 'can' ? 'active' : ''}
              onClick={() => setActiveTab('can')}
            >
              CAN/TWAI
            </button>
            <button
              className={activeTab === 'gpio' ? 'active' : ''}
              onClick={() => setActiveTab('gpio')}
            >
              GPIO
            </button>
            <button
              className={activeTab === 'sd' ? 'active' : ''}
              onClick={() => setActiveTab('sd')}
            >
              SD Card
            </button>
          </div>
        </aside>

        <main className="content">
          {activeTab === 'scenario' && (
            <ScenarioEditor
              scenario={scenario}
              onChange={setScenario}
            />
          )}
          {activeTab === 'map' && (
            <div className="map-gps-container">
              <div className="map-section">
                <MapEditor connected={connected} />
              </div>
              <div className="gps-control-section">
                <GpsControl connected={connected} />
              </div>
            </div>
          )}
          {activeTab === 'imu' && (
            <ImuWidget onUpdate={handleImuUpdate} connected={connected} />
          )}
          {activeTab === 'can' && (
            <CanViewer
              messages={canMessages}
              onSendFrame={handleSendCanFrame}
              connected={connected}
            />
          )}
          {activeTab === 'gpio' && (
            <GpioControl connected={connected} />
          )}
          {activeTab === 'sd' && (
            <SdEmulator connected={connected} />
          )}
        </main>
      </div>
    </div>
  );
}

export default App;
