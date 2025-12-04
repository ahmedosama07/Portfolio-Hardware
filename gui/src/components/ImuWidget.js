import React, { useState, useRef } from 'react';
import { Canvas, useFrame } from '@react-three/fiber';
import { OrbitControls, Box } from '@react-three/drei';

function RotatingBox({ rotation, onRotationChange }) {
  const meshRef = useRef();

  useFrame(() => {
    if (meshRef.current) {
      const euler = meshRef.current.rotation;
      
      const accel_x = Math.sin(euler.y) * 9.81;
      const accel_y = -Math.sin(euler.x) * 9.81;
      const accel_z = Math.cos(euler.x) * Math.cos(euler.y) * 9.81;
      
      onRotationChange({
        accel_x,
        accel_y,
        accel_z,
        gyro_x: 0,
        gyro_y: 0,
        gyro_z: 0
      });
    }
  });

  return (
    <Box ref={meshRef} args={[2, 1, 3]} rotation={rotation}>
      <meshStandardMaterial color="orange" />
    </Box>
  );
}

function ImuWidget({ onUpdate, connected }) {
  const [rotation, setRotation] = useState([0, 0, 0]);
  const [imuData, setImuData] = useState({
    accel_x: 0,
    accel_y: 0,
    accel_z: 9.81,
    gyro_x: 0,
    gyro_y: 0,
    gyro_z: 0
  });
  const [autoSend, setAutoSend] = useState(false);

  const handleRotationChange = (data) => {
    setImuData(data);
    if (autoSend && connected) {
      onUpdate(data);
    }
  };

  const handleManualSend = () => {
    if (connected) {
      onUpdate(imuData);
    }
  };

  const handleRotationInputChange = (axis, value) => {
    const newRotation = [...rotation];
    const axisIndex = { x: 0, y: 1, z: 2 }[axis];
    newRotation[axisIndex] = (parseFloat(value) * Math.PI) / 180;
    setRotation(newRotation);
  };

  return (
    <div className="imu-widget">
      <h2>IMU Emulator</h2>

      <div className="imu-container">
        <div className="canvas-container">
          <Canvas camera={{ position: [5, 5, 5], fov: 50 }}>
            <ambientLight intensity={0.5} />
            <spotLight position={[10, 10, 10]} angle={0.15} penumbra={1} />
            <RotatingBox rotation={rotation} onRotationChange={handleRotationChange} />
            <OrbitControls 
              onChange={(e) => {
                if (e && e.target && e.target.object && e.target.object.rotation) {
                  setRotation([
                    e.target.object.rotation.x,
                    e.target.object.rotation.y,
                    e.target.object.rotation.z
                  ]);
                }
              }}
            />
            <gridHelper args={[10, 10]} />
          </Canvas>
        </div>

        <div className="imu-controls">
          <h3>Rotation (degrees)</h3>
          <div className="form-group">
            <label>Roll (X):</label>
            <input 
              type="number"
              value={((rotation[0] * 180) / Math.PI).toFixed(1)}
              onChange={(e) => handleRotationInputChange('x', e.target.value)}
              step="5"
            />
          </div>
          <div className="form-group">
            <label>Pitch (Y):</label>
            <input 
              type="number"
              value={((rotation[1] * 180) / Math.PI).toFixed(1)}
              onChange={(e) => handleRotationInputChange('y', e.target.value)}
              step="5"
            />
          </div>
          <div className="form-group">
            <label>Yaw (Z):</label>
            <input 
              type="number"
              value={((rotation[2] * 180) / Math.PI).toFixed(1)}
              onChange={(e) => handleRotationInputChange('z', e.target.value)}
              step="5"
            />
          </div>

          <h3>Current Readings</h3>
          <div className="readings">
            <div className="reading-group">
              <h4>Accelerometer (m/s²)</h4>
              <div>X: {imuData.accel_x.toFixed(2)}</div>
              <div>Y: {imuData.accel_y.toFixed(2)}</div>
              <div>Z: {imuData.accel_z.toFixed(2)}</div>
            </div>
            <div className="reading-group">
              <h4>Gyroscope (°/s)</h4>
              <div>X: {imuData.gyro_x.toFixed(2)}</div>
              <div>Y: {imuData.gyro_y.toFixed(2)}</div>
              <div>Z: {imuData.gyro_z.toFixed(2)}</div>
            </div>
          </div>

          <div className="send-controls">
            <label>
              <input 
                type="checkbox"
                checked={autoSend}
                onChange={(e) => setAutoSend(e.target.checked)}
              />
              Auto-send on change
            </label>
            <button onClick={handleManualSend} disabled={!connected || autoSend}>
              Send to Device
            </button>
          </div>
        </div>
      </div>
    </div>
  );
}

export default ImuWidget;
