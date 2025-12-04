import React, { useState, useEffect, useCallback } from 'react';

function ConnectionPanel({ connected, onConnect, onDisconnect }) {
  const [ports, setPorts] = useState([]);
  const [selectedPort, setSelectedPort] = useState('');
  const [baudRate, setBaudRate] = useState(115200);

  const refreshPorts = useCallback(async () => {
    if (window.electronAPI) {
      const portList = await window.electronAPI.listSerialPorts();
      setPorts(portList);
      if (portList.length > 0 && !selectedPort) {
        setSelectedPort(portList[0].path);
      }
    }
  }, [selectedPort]);

  useEffect(() => {
    refreshPorts();
  }, [refreshPorts]);

  return (
    <div className="connection-panel">
      <h3>Connection</h3>
      <div className="form-group">
        <label>Serial Port:</label>
        <select 
          value={selectedPort} 
          onChange={(e) => setSelectedPort(e.target.value)}
          disabled={connected}
        >
          {ports.map(port => (
            <option key={port.path} value={port.path}>
              {port.path} {port.manufacturer ? `(${port.manufacturer})` : ''}
            </option>
          ))}
        </select>
        <button onClick={refreshPorts} disabled={connected}>Refresh</button>
      </div>
      
      <div className="form-group">
        <label>Baud Rate:</label>
        <select 
          value={baudRate} 
          onChange={(e) => setBaudRate(Number(e.target.value))}
          disabled={connected}
        >
          <option value={9600}>9600</option>
          <option value={115200}>115200</option>
          <option value={230400}>230400</option>
          <option value={460800}>460800</option>
          <option value={921600}>921600</option>
        </select>
      </div>

      {!connected ? (
        <button 
          onClick={() => onConnect(selectedPort, baudRate)}
          disabled={!selectedPort}
          className="btn-primary"
        >
          Connect
        </button>
      ) : (
        <button onClick={onDisconnect} className="btn-danger">
          Disconnect
        </button>
      )}
    </div>
  );
}

export default ConnectionPanel;
