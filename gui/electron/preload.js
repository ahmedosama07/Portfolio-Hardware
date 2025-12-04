const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('electronAPI', {
  // Serial port operations
  listSerialPorts: () => ipcRenderer.invoke('serial:list'),
  connectSerial: (port, baudRate) => ipcRenderer.invoke('serial:connect', port, baudRate),
  disconnectSerial: () => ipcRenderer.invoke('serial:disconnect'),
  sendSerial: (data) => ipcRenderer.invoke('serial:send', data),
  
  // Event listeners
  onSerialData: (callback) => {
    ipcRenderer.on('serial:data', (event, data) => callback(data));
  },
  onSerialError: (callback) => {
    ipcRenderer.on('serial:error', (event, error) => callback(error));
  },
  
  // Device operations
  getDeviceStatus: () => ipcRenderer.invoke('serial:send', { cmd: 'get_status' })
});
