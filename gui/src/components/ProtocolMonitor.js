// src/components/ProtocolMonitor.js
import React from 'react';

function ProtocolMonitor({ logs }) {
  const getProtocolColor = (type) => {
    switch(type) {
      case 'i2c_data': return 'i2c';
      case 'spi_data': return 'spi';
      case 'uart_data': return 'uart';
      case 'twai_rx': return 'can';
      default: return '';
    }
  };

  const formatData = (data) => {
    if (!data) return 'No data';
    
    if (data.data && Array.isArray(data.data)) {
      return data.data.map(b => b.toString(16).padStart(2, '0').toUpperCase()).join(' ');
    }
    
    return JSON.stringify(data).slice(0, 100) + (JSON.stringify(data).length > 100 ? '...' : '');
  };

  return (
    <div className="protocol-monitor">
      <h2>Protocol Monitor</h2>
      <div className="protocol-log">
        {logs.length === 0 ? (
          <div className="no-logs">No protocol data received yet</div>
        ) : (
          logs.slice().reverse().map((log, idx) => (
            <div key={idx} className={`protocol-entry ${getProtocolColor(log.type)}`}>
              <div className="protocol-header">
                <span className="protocol-type">{log.type}</span>
                <span className="protocol-time">{log.timestamp ? log.timestamp.slice(11, 23) : 'N/A'}</span>
              </div>
              <div className="protocol-data">
                {formatData(log.data)}
              </div>
            </div>
          ))
        )}
      </div>
    </div>
  );
}

export default ProtocolMonitor;