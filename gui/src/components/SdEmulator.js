import React, { useState } from 'react';

function SdEmulator({ connected }) {
  const [files, setFiles] = useState([
    { name: 'carData.txt', size: 2048, type: 'text' },
    { name: 'logs.bin', size: 4096, type: 'binary' },
  ]);
  const [selectedFile, setSelectedFile] = useState(null);
  const [fileContent, setFileContent] = useState('');

  const createFile = () => {
    const fileName = prompt('Enter file name:');
    if (fileName) {
      setFiles([...files, {
        name: fileName,
        size: 0,
        type: 'text'
      }]);
    }
  };

  const viewFile = async (file) => {
    setSelectedFile(file);
    
    try {
      await window.electronAPI.sendSerial({
        cmd: 'sd_read',
        filename: file.name
      });
      // Response will come through serial data handler
      setFileContent('Reading file...');
    } catch (error) {
      console.error('Failed to read file:', error);
    }
  };

  const deleteFile = (fileName) => {
    if (window.confirm(`Delete ${fileName}?`)) {
      setFiles(files.filter(f => f.name !== fileName));
      
      if (connected) {
        window.electronAPI.sendSerial({
          cmd: 'sd_delete',
          filename: fileName
        });
      }
    }
  };

  const formatSize = (bytes) => {
    if (bytes < 1024) return bytes + ' B';
    if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + ' KB';
    return (bytes / (1024 * 1024)).toFixed(1) + ' MB';
  };

  return (
    <div className="sd-emulator">
      <h2>SD Card Emulator</h2>
      
      <div className="sd-info">
        <div className="sd-stat">
          <span className="stat-label">Total Files:</span>
          <span className="stat-value">{files.length}</span>
        </div>
        <div className="sd-stat">
          <span className="stat-label">Total Size:</span>
          <span className="stat-value">
            {formatSize(files.reduce((sum, f) => sum + f.size, 0))}
          </span>
        </div>
        <div className="sd-stat">
          <span className="stat-label">Status:</span>
          <span className="stat-value status-mounted">Mounted</span>
        </div>
      </div>

      <button onClick={createFile} disabled={!connected} className="btn-create">
        + Create New File
      </button>

      <div className="file-list">
        <table>
          <thead>
            <tr>
              <th>Name</th>
              <th>Size</th>
              <th>Type</th>
              <th>Actions</th>
            </tr>
          </thead>
          <tbody>
            {files.map((file, index) => (
              <tr key={index}>
                <td className="file-name">{file.name}</td>
                <td>{formatSize(file.size)}</td>
                <td><span className={`file-type ${file.type}`}>{file.type}</span></td>
                <td className="file-actions">
                  <button onClick={() => viewFile(file)} disabled={!connected}>
                    View
                  </button>
                  <button onClick={() => deleteFile(file.name)} disabled={!connected}>
                    Delete
                  </button>
                </td>
              </tr>
            ))}
          </tbody>
        </table>
      </div>

      {selectedFile && (
        <div className="file-viewer">
          <h3>File: {selectedFile.name}</h3>
          <pre className="file-content">{fileContent || 'No content loaded'}</pre>
        </div>
      )}

      <div className="sd-info-panel">
        <h3>SD Card Emulation Info</h3>
        <p><strong>Mode:</strong> SPI Slave emulation</p>
        <p><strong>Supported:</strong> CMD0, CMD8, CMD17, CMD24 (basic read/write)</p>
        <p><strong>Storage:</strong> Backed by ESP32 flash memory</p>
      </div>
    </div>
  );
}

export default SdEmulator;
