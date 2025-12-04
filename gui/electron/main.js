const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('path');
const { SerialPort } = require('serialport');

let mainWindow;
let serialPort = null;

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1400,
    height: 900,
    webPreferences: {
      nodeIntegration: false,
      contextIsolation: true,
      preload: path.join(__dirname, 'preload.js')
    }
  });

  const isDev = process.env.NODE_ENV !== 'production';
  
  if (isDev) {
    mainWindow.loadURL('http://localhost:3000');
    mainWindow.webContents.openDevTools();
  } else {
    mainWindow.loadFile(path.join(__dirname, '../build/index.html'));
  }

  mainWindow.on('closed', () => {
    mainWindow = null;
  });
}

// Function to process complete JSON messages
function processCompleteMessage(messageBuffer) {
  // Sometimes multiple JSON objects can be concatenated
  // Try to parse the entire buffer first
  try {
    const json = JSON.parse(messageBuffer);
    mainWindow.webContents.send('serial:data', json);
    return;
  } catch (e) {
    // If that fails, try to find valid JSON objects within the buffer
    console.log('Trying to extract JSON from buffer:', messageBuffer);
  }
  
  // Try to extract individual JSON objects
  let start = 0;
  let depth = 0;
  let inString = false;
  let escapeNext = false;
  
  for (let i = 0; i < messageBuffer.length; i++) {
    const char = messageBuffer[i];
    
    if (escapeNext) {
      escapeNext = false;
      continue;
    }
    
    if (char === '\\') {
      escapeNext = true;
      continue;
    }
    
    if (char === '"' && !escapeNext) {
      inString = !inString;
      continue;
    }
    
    if (!inString) {
      if (char === '{') {
        if (depth === 0) {
          start = i;
        }
        depth++;
      } else if (char === '}') {
        depth--;
        if (depth === 0) {
          // Found a complete JSON object
          const jsonStr = messageBuffer.substring(start, i + 1);
          try {
            const json = JSON.parse(jsonStr);
            mainWindow.webContents.send('serial:data', json);
          } catch (e) {
            console.error('Failed to parse extracted JSON:', e);
            console.error('Extracted string:', jsonStr);
          }
        }
      }
    }
  }
}

app.on('ready', createWindow);

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') {
    app.quit();
  }
});

app.on('activate', () => {
  if (mainWindow === null) {
    createWindow();
  }
});

ipcMain.handle('serial:list', async () => {
  try {
    const ports = await SerialPort.list();
    return ports.map(port => ({
      path: port.path,
      manufacturer: port.manufacturer,
      serialNumber: port.serialNumber,
      productId: port.productId,
      vendorId: port.vendorId
    }));
  } catch (error) {
    console.error('Error listing ports:', error);
    return [];
  }
});

ipcMain.handle('serial:connect', async (event, portPath, baudRate = 115200) => {
  try {
    if (serialPort && serialPort.isOpen) {
      serialPort.close();
    }

    serialPort = new SerialPort({
      path: portPath,
      baudRate: baudRate,
      dataBits: 8,
      stopBits: 1,
      parity: 'none'
    });

    let buffer = '';
    let inMessage = false;
    
    serialPort.on('data', (data) => {
      const str = data.toString();
      
      for (let char of str) {
        if (char === '\x02') {
          // Start of message
          inMessage = true;
          buffer = '';
        } else if (char === '\x03' && inMessage) {
          // End of message
          inMessage = false;
          if (buffer.length > 0) {
            // Process the complete message
            processCompleteMessage(buffer);
          }
          buffer = '';
        } else if (inMessage) {
          // Only accumulate data when we're inside a message
          buffer += char;
        }
      }
      
      // If we have data in buffer but not in a message, try to process it
      // This handles cases where ETX might be missing
      if (buffer.length > 1000) { // Prevent buffer overflow
        console.warn('Buffer getting too large, clearing:', buffer.length);
        buffer = '';
      }
    });

    serialPort.on('error', (err) => {
      console.error('Serial port error:', err);
      mainWindow.webContents.send('serial:error', err.message);
    });

    return { success: true, port: portPath };
  } catch (error) {
    console.error('Connection error:', error);
    return { success: false, error: error.message };
  }
});

ipcMain.handle('serial:disconnect', async () => {
  if (serialPort && serialPort.isOpen) {
    serialPort.close();
    serialPort = null;
  }
  return { success: true };
});

ipcMain.handle('serial:send', async (event, data) => {
  return new Promise((resolve, reject) => {
    if (!serialPort || !serialPort.isOpen) {
      reject(new Error('Serial port not connected'));
      return;
    }

    const jsonStr = JSON.stringify(data);
    const frame = '\x02' + jsonStr + '\x03';
    
    serialPort.write(frame, (error) => {
      if (error) {
        reject(error);
      } else {
        resolve({ success: true });
      }
    });
  });
});
