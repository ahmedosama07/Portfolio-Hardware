import React, { useState, useEffect } from 'react';

function CanViewer({ messages, onSendFrame, connected }) {
  const [canId, setCanId] = useState('123');
  const [data0, setData0] = useState('01');
  const [data1, setData1] = useState('02');
  const [data2, setData2] = useState('03');
  const [data3, setData3] = useState('04');
  const [data4, setData4] = useState('05');
  const [data5, setData5] = useState('06');
  const [data6, setData6] = useState('07');
  const [data7, setData7] = useState('08');
  const [filter, setFilter] = useState('');
  const [activeTab, setActiveTab] = useState('messages');
  
  // Rules and OBD2 state
  const [rules, setRules] = useState([]);
  const [newRule, setNewRule] = useState({
    triggerId: '',
    triggerData: '',
    responseType: 'constant',
    responseValue: '',
    responseId: '',
    minValue: 0,
    maxValue: 100,
    functionBody: 'return data[0] + 1;'
  });
  const [obd2Enabled, setObd2Enabled] = useState(false);
  const [supportedPids, setSupportedPids] = useState({});
  const [obd2Values, setObd2Values] = useState({});
  const [obd2Mode, setObd2Mode] = useState('01'); // Default to Mode 01
  const [dtcCodes, setDtcCodes] = useState([]); // Diagnostic Trouble Codes

  // Standard OBD2 Modes and PIDs
  const obd2Modes = {
    '01': { name: 'Current Data', description: 'Real-time sensor data' },
    '02': { name: 'Freeze Frame Data', description: 'Snapshot of data at time of DTC' },
    '03': { name: 'Stored DTCs', description: 'Diagnostic Trouble Codes' },
    '04': { name: 'Clear DTCs', description: 'Clear diagnostic information' },
    '05': { name: 'O2 Sensor Test', description: 'Oxygen sensor monitoring' },
    '06': { name: 'Non-Continuous Test', description: 'Test results for non-continuous monitors' },
    '07': { name: 'Pending DTCs', description: 'DTCs detected in current driving cycle' },
    '08': { name: 'Control Operation', description: 'Control of on-board systems' },
    '09': { name: 'Vehicle Info', description: 'Vehicle information' },
    '0A': { name: 'Permanent DTCs', description: 'Permanent diagnostic trouble codes' }
  };

  // Standard OBD2 PIDs for different modes
  const standardPids = {
    '01': { // Current Data
      '00': { name: 'PIDs supported [01-20]', type: 'bitmask', editable: false },
      '01': { name: 'Monitor status since DTCs cleared', type: 'bitmask', editable: false },
      '04': { name: 'Calculated engine load', type: 'percentage', min: 0, max: 100, unit: '%' },
      '05': { name: 'Engine coolant temperature', type: 'temperature', min: -40, max: 215, unit: '°C' },
      '0C': { name: 'Engine RPM', type: 'rpm', min: 0, max: 16383.75, unit: 'RPM' },
      '0D': { name: 'Vehicle speed', type: 'speed', min: 0, max: 255, unit: 'km/h' },
      '0F': { name: 'Intake air temperature', type: 'temperature', min: -40, max: 215, unit: '°C' },
      '10': { name: 'MAF air flow rate', type: 'flow', min: 0, max: 655.35, unit: 'g/s' },
      '11': { name: 'Throttle position', type: 'percentage', min: 0, max: 100, unit: '%' },
      '13': { name: 'O2 sensors present', type: 'bitmask', editable: false },
      '1F': { name: 'Run time since engine start', type: 'time', min: 0, max: 65535, unit: 'seconds' },
      '2F': { name: 'Fuel level input', type: 'percentage', min: 0, max: 100, unit: '%' },
      '46': { name: 'Ambient air temperature', type: 'temperature', min: -40, max: 215, unit: '°C' }
    },
    '02': { // Freeze Frame Data (same PIDs as Mode 01 but stored values)
      '00': { name: 'PIDs supported [01-20]', type: 'bitmask', editable: false },
      '04': { name: 'Calculated engine load (frozen)', type: 'percentage', min: 0, max: 100, unit: '%' },
      '05': { name: 'Engine coolant temperature (frozen)', type: 'temperature', min: -40, max: 215, unit: '°C' },
      '0C': { name: 'Engine RPM (frozen)', type: 'rpm', min: 0, max: 16383.75, unit: 'RPM' },
      '0D': { name: 'Vehicle speed (frozen)', type: 'speed', min: 0, max: 255, unit: 'km/h' }
    },
    '09': { // Vehicle Information
      '00': { name: 'PIDs supported [01-20]', type: 'bitmask', editable: false },
      '02': { name: 'VIN', type: 'string', value: '1HGCM82633A123456', editable: true },
      '0A': { name: 'ECU Name', type: 'string', value: 'EMS-3200', editable: true },
      '0D': { name: 'Calibration ID', type: 'string', value: 'CAL1234567890', editable: true }
    }
  };

  // Common DTC codes for simulation
  const commonDtcs = [
    { code: 'P0101', description: 'Mass Air Flow Circuit Range/Performance' },
    { code: 'P0300', description: 'Random/Multiple Cylinder Misfire Detected' },
    { code: 'P0420', description: 'Catalyst System Efficiency Below Threshold' },
    { code: 'P0128', description: 'Coolant Thermostat (Coolant Temperature Below Thermostat Regulating Temperature)' },
    { code: 'P0442', description: 'Evaporative Emission Control System Leak Detected (small leak)' },
    { code: 'P0171', description: 'System Too Lean (Bank 1)' },
    { code: 'P0401', description: 'Exhaust Gas Recirculation Flow Insufficient Detected' }
  ];

  // Initialize OBD2 values
  useEffect(() => {
    const initialValues = {};
    Object.keys(standardPids['01']).forEach(pid => {
      if (standardPids['01'][pid].editable !== false && standardPids['01'][pid].type !== 'string') {
        initialValues[`01_${pid}`] = Math.round((standardPids['01'][pid].min + standardPids['01'][pid].max) / 2);
      }
    });
    
    // Initialize freeze frame values (slightly different from current)
    Object.keys(standardPids['02']).forEach(pid => {
      if (standardPids['02'][pid].editable !== false && standardPids['02'][pid].type !== 'string') {
        const baseValue = Math.round((standardPids['02'][pid].min + standardPids['02'][pid].max) / 2);
        initialValues[`02_${pid}`] = baseValue + Math.round((Math.random() - 0.5) * 20);
      }
    });
    
    setObd2Values(initialValues);
    
    // Initialize supported PIDs bitmask
    const supported = {
      '01_00': 'BE1FA813', // PIDs 01-20 supported for Mode 01
      '01_20': '80000000', // PIDs 21-40 (only 20 supported)
      '02_00': 'BE1FA810', // PIDs 01-20 supported for Mode 02 (subset)
      '09_00': '00000604'  // PIDs supported for Mode 09
    };
    setSupportedPids(supported);

    // Initialize with some random DTCs
    setDtcCodes(commonDtcs.slice(0, 3));
  }, []);

  // Auto-respond to OBD2 requests
  useEffect(() => {
    if (!obd2Enabled) return;

    messages.forEach(msg => {
      // Check for OBD2 request (ID 0x7DF)
      if (msg.id === 0x7DF && msg.data.length >= 3) {
        const mode = msg.data[1].toString(16).toUpperCase().padStart(2, '0');
        const pid = msg.data[2].toString(16).toUpperCase().padStart(2, '0');
        
        handleObd2Request(mode, pid, msg);
      }
      
      // Check for rules
      rules.forEach(rule => {
        if (rule.enabled && matchesRule(msg, rule)) {
          handleRuleResponse(rule, msg);
        }
      });
    });
  }, [messages, obd2Enabled, rules, dtcCodes]);

  const handleSend = () => {
    const dataBytes = [
      parseInt(data0, 16) || 0,
      parseInt(data1, 16) || 0,
      parseInt(data2, 16) || 0,
      parseInt(data3, 16) || 0,
      parseInt(data4, 16) || 0,
      parseInt(data5, 16) || 0,
      parseInt(data6, 16) || 0,
      parseInt(data7, 16) || 0
    ];
    onSendFrame(canId, dataBytes);
  };

  const matchesRule = (message, rule) => {
    // Check ID match
    if (parseInt(rule.triggerId, 16) !== message.id) return false;
    
    // Check data pattern if specified
    if (rule.triggerData) {
      const triggerBytes = rule.triggerData.split(' ').map(b => parseInt(b, 16));
      for (let i = 0; i < triggerBytes.length; i++) {
        if (message.data[i] !== triggerBytes[i]) return false;
      }
    }
    
    return true;
  };

  const handleRuleResponse = (rule, triggerMessage) => {
    let responseData = [];
    
    switch (rule.responseType) {
      case 'constant':
        responseData = rule.responseValue.split(' ').map(b => parseInt(b, 16));
        break;
      case 'random':
        const min = parseInt(rule.minValue);
        const max = parseInt(rule.maxValue);
        responseData = Array(8).fill(0).map(() => 
          Math.floor(Math.random() * (max - min + 1)) + min
        );
        break;
      case 'function':
        try {
          const func = new Function('data', rule.functionBody);
          responseData = func(triggerMessage.data);
          if (!Array.isArray(responseData)) {
            responseData = [responseData];
          }
        } catch (error) {
          console.error('Error executing rule function:', error);
          return;
        }
        break;
    }
    
    const responseId = rule.responseId || rule.triggerId;
    onSendFrame(responseId, responseData);
  };

  const handleObd2Request = (mode, pid, request) => {
    let responseData = [];
    
    switch (mode) {
      case '01': // Current Data
      case '02': // Freeze Frame Data
        handleMode0102(mode, pid, responseData);
        break;
      case '03': // Stored DTCs
        handleMode03(responseData);
        break;
      case '04': // Clear DTCs
        handleMode04(responseData);
        break;
      case '07': // Pending DTCs
        handleMode07(responseData);
        break;
      case '09': // Vehicle Information
        handleMode09(pid, responseData);
        break;
      default:
        // Negative response for unsupported mode
        responseData = [0x03, 0x7F, parseInt(mode, 16), 0x12]; // Service not supported
    }
    
    // Send OBD2 response (ID 0x7E8)
    if (responseData.length > 0) {
      onSendFrame('7E8', responseData);
    }
  };

  const handleMode0102 = (mode, pid, responseData) => {
    const pidKey = `${mode}_${pid}`;
    console.log(`🔧 handleMode0102: mode=${mode}, pid=${pid}, pidKey=${pidKey}`);

    
    switch (pid) {
      case '00': // Supported PIDs
      console.log(`📊 PID 00 - supportedPids[${pidKey}]:`, supportedPids[pidKey]);
        const bytes = hexToBytes(supportedPids[pidKey] || '00000000');
        console.log(`📊 PID 00 - hexToBytes result:`, bytes);
        
  // CORRECT: First byte should be total data bytes (mode+PID+bitmask = 6 bytes)
  responseData.push(0x04, 0x40 + parseInt(mode, 16), 0x00);
  responseData.push(...bytes);
        console.log(`📤 PID 00 Final Response:`, responseData);
        break;
      case '20': // Supported PIDs 21-40
      console.log(`📊 PID 20 - supportedPids[${pidKey}]:`, supportedPids[pidKey]);
        const bytes20 = hexToBytes(supportedPids[pidKey] || '00000000');
        console.log(`📊 PID 20 - hexToBytes result:`, bytes20);
        responseData.push(0x04, 0x40 + parseInt(mode, 16), parseInt(pid, 16));
        responseData.push(...bytes20);
        console.log(`📤 PID 20 Final Response:`, responseData);
        break;
      default:
        if (obd2Values[pidKey] !== undefined) {
          const value = obd2Values[pidKey];
          const pidInfo = standardPids[mode]?.[pid];
          
          if (pidInfo) {
            switch (pidInfo.type) {
              case 'percentage':
              case 'temperature':
                responseData.push(0x03, 0x40 + parseInt(mode, 16), parseInt(pid, 16), value);
                break;
              case 'rpm':
                const rpmValue = Math.round(value * 4);
                responseData.push(0x04, 0x40 + parseInt(mode, 16), parseInt(pid, 16));
                responseData.push((rpmValue >> 8) & 0xFF, rpmValue & 0xFF);
                break;
              case 'speed':
                responseData.push(0x03, 0x40 + parseInt(mode, 16), parseInt(pid, 16), value);
                break;
              case 'flow':
                const flowValue = Math.round(value * 100);
                responseData.push(0x04, 0x40 + parseInt(mode, 16), parseInt(pid, 16));
                responseData.push((flowValue >> 8) & 0xFF, flowValue & 0xFF);
                break;
              case 'time':
                responseData.push(0x04, 0x40 + parseInt(mode, 16), parseInt(pid, 16));
                responseData.push((value >> 8) & 0xFF, value & 0xFF);
                break;
              default:
                responseData.push(0x03, 0x40 + parseInt(mode, 16), parseInt(pid, 16), value);
            }
          }
        } else {
          // Negative response for unsupported PID
          responseData.push(0x03, 0x7F, parseInt(pid, 16), 0x12);
        }
    }
  };

  const handleMode03 = (responseData) => {
    // Return stored DTCs
    if (dtcCodes.length === 0) {
      responseData.push(0x02, 0x43, 0x00); // No DTCs
    } else {
      responseData.push(0x02 + dtcCodes.length * 2, 0x43, dtcCodes.length);
      dtcCodes.forEach(dtc => {
        const dtcBytes = dtcToBytes(dtc.code);
        responseData.push(...dtcBytes);
      });
    }
  };

  const handleMode04 = (responseData) => {
    // Clear DTCs and send positive response
    setDtcCodes([]);
    responseData.push(0x01, 0x44);
  };

  const handleMode07 = (responseData) => {
    // Return pending DTCs (subset of stored DTCs for simulation)
    const pendingDtcs = dtcCodes.slice(0, Math.max(1, dtcCodes.length - 1));
    if (pendingDtcs.length === 0) {
      responseData.push(0x02, 0x47, 0x00);
    } else {
      responseData.push(0x02 + pendingDtcs.length * 2, 0x47, pendingDtcs.length);
      pendingDtcs.forEach(dtc => {
        const dtcBytes = dtcToBytes(dtc.code);
        responseData.push(...dtcBytes);
      });
    }
  };

  const handleMode09 = (pid, responseData) => {
    const pidKey = `09_${pid}`;
    
    switch (pid) {
      case '00': // Supported PIDs
        responseData.push(0x06, 0x49, 0x00);
        responseData.push(...hexToBytes(supportedPids[pidKey] || '00000000'));
        break;
      case '02': // VIN
        const vin = standardPids['09']['02'].value;
        responseData.push(0x04 + vin.length, 0x49, 0x02);
        responseData.push(...stringToBytes(vin));
        break;
      case '0A': // ECU Name
        const ecuName = standardPids['09']['0A'].value;
        responseData.push(0x04 + ecuName.length, 0x49, 0x0A);
        responseData.push(...stringToBytes(ecuName));
        break;
      case '0D': // Calibration ID
        const calId = standardPids['09']['0D'].value;
        responseData.push(0x04 + calId.length, 0x49, 0x0D);
        responseData.push(...stringToBytes(calId));
        break;
      default:
        responseData.push(0x03, 0x7F, parseInt(pid, 16), 0x12);
    }
  };

  const dtcToBytes = (dtcCode) => {
    // Convert DTC code (e.g., "P0101") to two bytes
    const firstChar = dtcCode.charAt(0);
    const digits = dtcCode.substring(1);
    
    let firstByte = 0;
    switch (firstChar) {
      case 'P': firstByte = 0x00; break;
      case 'C': firstByte = 0x40; break;
      case 'B': firstByte = 0x80; break;
      case 'U': firstByte = 0xC0; break;
    }
    
    const firstDigit = parseInt(digits.charAt(0), 16);
    const secondDigit = parseInt(digits.charAt(1), 16);
    const thirdFourth = parseInt(digits.substring(2), 10);
    
    firstByte |= (firstDigit << 4) | secondDigit;
    const secondByte = thirdFourth;
    
    return [firstByte, secondByte];
  };

  const hexToBytes = (hexString) => {
    const bytes = [];
    for (let i = 0; i < hexString.length; i += 2) {
      bytes.push(parseInt(hexString.substr(i, 2), 16));
    }
    return bytes;
  };

  const stringToBytes = (str) => {
    const bytes = [];
    for (let i = 0; i < str.length; i++) {
      bytes.push(str.charCodeAt(i));
    }
    return bytes;
  };

  const addRule = () => {
    const rule = {
      ...newRule,
      id: Date.now(),
      enabled: true
    };
    setRules([...rules, rule]);
    setNewRule({
      triggerId: '',
      triggerData: '',
      responseType: 'constant',
      responseValue: '',
      responseId: '',
      minValue: 0,
      maxValue: 100,
      functionBody: 'return data[0] + 1;'
    });
  };

  const deleteRule = (id) => {
    setRules(rules.filter(rule => rule.id !== id));
  };

  const toggleRule = (id) => {
    setRules(rules.map(rule => 
      rule.id === id ? { ...rule, enabled: !rule.enabled } : rule
    ));
  };

  const updateObd2Value = (mode, pid, value) => {
    const pidKey = `${mode}_${pid}`;
    if (typeof value === 'string') {
      // Update string values (like VIN, ECU name)
      if (standardPids[mode] && standardPids[mode][pid]) {
        standardPids[mode][pid].value = value;
      }
    } else {
      // Update numeric values
      setObd2Values({ ...obd2Values, [pidKey]: parseInt(value) });
    }
  };

  const addDtc = (dtcCode) => {
    const dtc = commonDtcs.find(d => d.code === dtcCode) || { code: dtcCode, description: 'Custom DTC' };
    if (!dtcCodes.find(d => d.code === dtcCode)) {
      setDtcCodes([...dtcCodes, dtc]);
    }
  };

  const removeDtc = (dtcCode) => {
    setDtcCodes(dtcCodes.filter(dtc => dtc.code !== dtcCode));
  };

  const clearAllDtcs = () => {
    setDtcCodes([]);
  };

  const filteredMessages = messages.filter(msg => {
    if (!filter) return true;
    return msg.id.toString(16).toLowerCase().includes(filter.toLowerCase());
  });

  const currentModePids = standardPids[obd2Mode] || {};

  return (
    <div className="can-viewer">
      <h2>CAN/TWAI Viewer</h2>

      <div className="can-tabs">
        <button 
          className={activeTab === 'messages' ? 'active' : ''}
          onClick={() => setActiveTab('messages')}
        >
          Messages
        </button>
        <button 
          className={activeTab === 'rules' ? 'active' : ''}
          onClick={() => setActiveTab('rules')}
        >
          Rules
        </button>
        <button 
          className={activeTab === 'obd2' ? 'active' : ''}
          onClick={() => setActiveTab('obd2')}
        >
          OBD2 Emulator
        </button>
      </div>

      {activeTab === 'messages' && (
        <>
          <div className="can-send-panel">
            <h3>Send Frame</h3>
            <div className="can-send-form">
              <div className="form-group inline">
                <label>ID (hex):</label>
                <input 
                  type="text"
                  value={canId}
                  onChange={(e) => setCanId(e.target.value)}
                  maxLength="8"
                />
              </div>

              <div className="data-bytes">
                <label>Data bytes (hex):</label>
                <div className="byte-inputs">
                  <input type="text" value={data0} onChange={(e) => setData0(e.target.value)} maxLength="2" />
                  <input type="text" value={data1} onChange={(e) => setData1(e.target.value)} maxLength="2" />
                  <input type="text" value={data2} onChange={(e) => setData2(e.target.value)} maxLength="2" />
                  <input type="text" value={data3} onChange={(e) => setData3(e.target.value)} maxLength="2" />
                  <input type="text" value={data4} onChange={(e) => setData4(e.target.value)} maxLength="2" />
                  <input type="text" value={data5} onChange={(e) => setData5(e.target.value)} maxLength="2" />
                  <input type="text" value={data6} onChange={(e) => setData6(e.target.value)} maxLength="2" />
                  <input type="text" value={data7} onChange={(e) => setData7(e.target.value)} maxLength="2" />
                </div>
              </div>

              <button onClick={handleSend} disabled={!connected}>Send Frame</button>
            </div>
          </div>

          <div className="can-receive-panel">
            <h3>Received Frames ({messages.length})</h3>
            <div className="form-group">
              <label>Filter by ID:</label>
              <input 
                type="text"
                value={filter}
                onChange={(e) => setFilter(e.target.value)}
                placeholder="Enter hex ID to filter..."
              />
            </div>

            <div className="message-list">
              <table>
                <thead>
                  <tr>
                    <th>ID</th>
                    <th>DLC</th>
                    <th>Data</th>
                    <th>Ext</th>
                    <th>RTR</th>
                  </tr>
                </thead>
                <tbody>
                  {filteredMessages.slice(-50).reverse().map((msg, idx) => (
                    <tr key={idx}>
                      <td>0x{msg.id.toString(16).toUpperCase().padStart(3, '0')}</td>
                      <td>{msg.dlc}</td>
                      <td className="data-cell">
                        {msg.data.map(b => b.toString(16).toUpperCase().padStart(2, '0')).join(' ')}
                      </td>
                      <td>{msg.extended ? '✓' : ''}</td>
                      <td>{msg.rtr ? '✓' : ''}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </div>
        </>
      )}

      {activeTab === 'rules' && (
        <div className="rules-panel">
          <h3>Rule-based Responses</h3>
          
          <div className="rule-form">
            <h4>Add New Rule</h4>
            <div className="form-row">
              <div className="form-group">
                <label>Trigger ID (hex):</label>
                <input 
                  type="text"
                  value={newRule.triggerId}
                  onChange={(e) => setNewRule({...newRule, triggerId: e.target.value})}
                  placeholder="e.g., 7DF"
                />
              </div>
              <div className="form-group">
                <label>Trigger Data (hex bytes, optional):</label>
                <input 
                  type="text"
                  value={newRule.triggerData}
                  onChange={(e) => setNewRule({...newRule, triggerData: e.target.value})}
                  placeholder="e.g., 02 01 0D"
                />
              </div>
            </div>

            <div className="form-row">
              <div className="form-group">
                <label>Response Type:</label>
                <select 
                  value={newRule.responseType}
                  onChange={(e) => setNewRule({...newRule, responseType: e.target.value})}
                >
                  <option value="constant">Constant Value</option>
                  <option value="random">Random Value</option>
                  <option value="function">JavaScript Function</option>
                </select>
              </div>
              <div className="form-group">
                <label>Response ID (hex):</label>
                <input 
                  type="text"
                  value={newRule.responseId}
                  onChange={(e) => setNewRule({...newRule, responseId: e.target.value})}
                  placeholder="e.g., 7E8"
                />
              </div>
            </div>

            {newRule.responseType === 'constant' && (
              <div className="form-group">
                <label>Response Data (hex bytes):</label>
                <input 
                  type="text"
                  value={newRule.responseValue}
                  onChange={(e) => setNewRule({...newRule, responseValue: e.target.value})}
                  placeholder="e.g., 03 41 0D 32"
                />
              </div>
            )}

            {newRule.responseType === 'random' && (
              <div className="form-row">
                <div className="form-group">
                  <label>Min Value:</label>
                  <input 
                    type="number"
                    value={newRule.minValue}
                    onChange={(e) => setNewRule({...newRule, minValue: e.target.value})}
                  />
                </div>
                <div className="form-group">
                  <label>Max Value:</label>
                  <input 
                    type="number"
                    value={newRule.maxValue}
                    onChange={(e) => setNewRule({...newRule, maxValue: e.target.value})}
                  />
                </div>
              </div>
            )}

            {newRule.responseType === 'function' && (
              <div className="form-group">
                <label>JavaScript Function:</label>
                <textarea 
                  value={newRule.functionBody}
                  onChange={(e) => setNewRule({...newRule, functionBody: e.target.value})}
                  placeholder="return data[0] + 1; // Must return array of bytes"
                  rows="4"
                />
                <small>Function receives 'data' parameter (trigger message data array) and must return array of bytes</small>
              </div>
            )}

            <button onClick={addRule}>Add Rule</button>
          </div>

          <div className="rules-list">
            <h4>Active Rules ({rules.filter(r => r.enabled).length})</h4>
            {rules.map(rule => (
              <div key={rule.id} className={`rule-item ${rule.enabled ? 'enabled' : 'disabled'}`}>
                <div className="rule-header">
                  <span className="rule-trigger">
                    ID: 0x{rule.triggerId} {rule.triggerData && `Data: ${rule.triggerData}`}
                  </span>
                  <div className="rule-actions">
                    <button 
                      onClick={() => toggleRule(rule.id)}
                      className={rule.enabled ? 'disable-btn' : 'enable-btn'}
                    >
                      {rule.enabled ? 'Disable' : 'Enable'}
                    </button>
                    <button onClick={() => deleteRule(rule.id)} className="delete-btn">Delete</button>
                  </div>
                </div>
                <div className="rule-response">
                  → Response: {rule.responseType} (ID: 0x{rule.responseId || rule.triggerId})
                </div>
              </div>
            ))}
          </div>
        </div>
      )}

      {activeTab === 'obd2' && (
        <div className="obd2-panel">
          <h3>OBD2 Emulator</h3>
          
          <div className="obd2-controls">
            <div className={`form-group inline obd2-toggle ${obd2Enabled ? 'enabled' : 'disabled'}`}>
              <label className="toggle-label">
                <input 
                  type="checkbox"
                  checked={obd2Enabled}
                  onChange={(e) => setObd2Enabled(e.target.checked)}
                />
                <span className="toggle-text">Enable OBD2 Emulation</span>
              </label>
            </div>
            
            <div className={`obd2-status ${obd2Enabled ? 'status-active' : 'status-inactive'}`}>
              <span className="status-indicator"></span>
              Status: {obd2Enabled ? 'Active' : 'Inactive'}
            </div>
          </div>

          <div className="obd2-mode-selector">
            <h4>OBD2 Mode Selection</h4>
            <div className="mode-buttons">
              {Object.entries(obd2Modes).map(([mode, info]) => (
                <button
                  key={mode}
                  className={`mode-btn ${obd2Mode === mode ? 'active' : ''}`}
                  onClick={() => setObd2Mode(mode)}
                >
                  <div className="mode-number">Mode {mode}</div>
                  <div className="mode-name">{info.name}</div>
                  <div className="mode-desc">{info.description}</div>
                </button>
              ))}
            </div>
          </div>

          {/* DTC Management for Mode 03/04/07 */}
          {(obd2Mode === '03' || obd2Mode === '04' || obd2Mode === '07') && (
            <div className="dtc-management">
              <h4>Diagnostic Trouble Codes (DTCs)</h4>
              <div className="dtc-controls">
                <div className="form-group inline">
                  <select 
                    value=""
                    onChange={(e) => e.target.value && addDtc(e.target.value)}
                  >
                    <option value="">Add DTC...</option>
                    {commonDtcs.map(dtc => (
                      <option key={dtc.code} value={dtc.code}>
                        {dtc.code} - {dtc.description}
                      </option>
                    ))}
                  </select>
                  <button onClick={clearAllDtcs} className="btn-danger">Clear All DTCs</button>
                </div>
              </div>
              <div className="dtc-list">
                {dtcCodes.map(dtc => (
                  <div key={dtc.code} className="dtc-item">
                    <span className="dtc-code">{dtc.code}</span>
                    <span className="dtc-desc">{dtc.description}</span>
                    <button onClick={() => removeDtc(dtc.code)} className="delete-btn">Remove</button>
                  </div>
                ))}
                {dtcCodes.length === 0 && (
                  <div className="no-dtcs">No DTCs stored</div>
                )}
              </div>
            </div>
          )}

          {/* Parameter Controls for Modes 01, 02, 09 */}
          {(obd2Mode === '01' || obd2Mode === '02' || obd2Mode === '09') && (
            <div className="obd2-pids">
              <h4>OBD2 Parameters (Mode {obd2Mode})</h4>
              <div className="pids-grid">
                {Object.entries(currentModePids).map(([pid, info]) => (
                  <div key={pid} className="pid-item">
                    <div className="pid-info">
                      <strong>PID {pid}:</strong> {info.name}
                      {info.unit && <span className="pid-unit"> ({info.unit})</span>}
                    </div>
                    {info.editable !== false && (
                      <div className="pid-control">
                        {info.type === 'string' ? (
                          <input 
                            type="text"
                            value={info.value || ''}
                            onChange={(e) => updateObd2Value(obd2Mode, pid, e.target.value)}
                            disabled={!obd2Enabled}
                            className={obd2Enabled ? 'enabled' : 'disabled'}
                            placeholder="Enter value..."
                          />
                        ) : (
                          <>
                            <input 
                              type="range"
                              min={info.min}
                              max={info.max}
                              value={obd2Values[`${obd2Mode}_${pid}`] || 0}
                              onChange={(e) => updateObd2Value(obd2Mode, pid, e.target.value)}
                              disabled={!obd2Enabled}
                              className={obd2Enabled ? 'enabled' : 'disabled'}
                            />
                            <input 
                              type="number"
                              value={obd2Values[`${obd2Mode}_${pid}`] || 0}
                              onChange={(e) => updateObd2Value(obd2Mode, pid, e.target.value)}
                              min={info.min}
                              max={info.max}
                              disabled={!obd2Enabled}
                              className={obd2Enabled ? 'enabled' : 'disabled'}
                            />
                          </>
                        )}
                      </div>
                    )}
                  </div>
                ))}
              </div>
            </div>
          )}

          <div className="obd2-info">
            <h4>OBD2 Information</h4>
            <p>• OBD2 requests on ID 0x7DF will be automatically responded to on ID 0x7E8</p>
            <p>• Supports multiple OBD2 modes with proper response framing</p>
            <p>• Mode {obd2Mode}: {obd2Modes[obd2Mode]?.description}</p>
          </div>
        </div>
      )}
    </div>
  );
}

export default CanViewer;