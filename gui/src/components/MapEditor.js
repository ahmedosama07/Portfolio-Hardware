import React, { useState, useRef, useEffect } from 'react';
import { MapContainer, TileLayer, Marker, Polyline, useMapEvents } from 'react-leaflet';
import 'leaflet/dist/leaflet.css';
import L from 'leaflet';
import GpsEmulator from '../devices/GpsEmulator';

// Fix for default marker icons
const defaultIcon = new L.Icon({
  iconUrl: 'https://unpkg.com/leaflet@1.7.1/dist/images/marker-icon.png',
  iconRetinaUrl: 'https://unpkg.com/leaflet@1.7.1/dist/images/marker-icon-2x.png',
  shadowUrl: 'https://unpkg.com/leaflet@1.7.1/dist/images/marker-shadow.png',
  iconSize: [25, 41],
  iconAnchor: [12, 41],
  popupAnchor: [1, -34],
  shadowSize: [41, 41]
});

const greenIcon = new L.Icon({
  iconUrl: 'https://raw.githubusercontent.com/pointhi/leaflet-color-markers/master/img/marker-icon-2x-green.png',
  shadowUrl: 'https://unpkg.com/leaflet@1.7.1/dist/images/marker-shadow.png',
  iconSize: [25, 41],
  iconAnchor: [12, 41],
  popupAnchor: [1, -34],
  shadowSize: [41, 41]
});

function MapClickHandler({ onMapClick }) {
  useMapEvents({
    click: (e) => {
      onMapClick(e.latlng);
    },
  });
  return null;
}

function MapEditor({ connected }) {
  const gpsEmulatorRef = useRef(null);
  const [waypoints, setWaypoints] = useState([]);
  const [speed, setSpeed] = useState(5.0);
  const [currentPosition, setCurrentPosition] = useState(0);
  const [isPlaying, setIsPlaying] = useState(false);
  const playIntervalRef = useRef(null);

  // Initialize GPS emulator
  useEffect(() => {
    gpsEmulatorRef.current = new GpsEmulator();
    return () => {
      if (gpsEmulatorRef.current) {
        gpsEmulatorRef.current.stop();
      }
      if (playIntervalRef.current) {
        clearInterval(playIntervalRef.current);
      }
    };
  }, []);

  // Send NMEA sentences
  const sendNmeaSentences = async (sentences) => {
    if (!connected || !window.electronAPI) return;

    try {
      for (const sentence of sentences) {
        await window.electronAPI.sendSerial({
          cmd: 'gps_proxy_send',
          nmea: sentence + '\r\n'
        });
      }
    } catch (error) {
      console.error('Failed to send NMEA:', error);
    }
  };

  // Calculate course between two points
  const calculateCourse = (lat1, lon1, lat2, lon2) => {
    const dLon = (lon2 - lon1) * Math.PI / 180;
    const y = Math.sin(dLon) * Math.cos(lat2 * Math.PI / 180);
    const x = Math.cos(lat1 * Math.PI / 180) * Math.sin(lat2 * Math.PI / 180) -
      Math.sin(lat1 * Math.PI / 180) * Math.cos(lat2 * Math.PI / 180) * Math.cos(dLon);
    let course = Math.atan2(y, x) * 180 / Math.PI;
    course = (course + 360) % 360;
    return course;
  };

  const handleMapClick = (latlng) => {
    if (isPlaying) return;

    const newWaypoint = {
      ...latlng,
      id: Date.now() + Math.random()
    };
    setWaypoints([...waypoints, newWaypoint]);
  };

  const clearPath = () => {
    if (isPlaying) handleStop();
    setWaypoints([]);
    setCurrentPosition(0);
  };

  const removeLast = () => {
    if (isPlaying) return;
    if (waypoints.length > 0) {
      const newWaypoints = waypoints.slice(0, -1);
      setWaypoints(newWaypoints);
      if (currentPosition >= newWaypoints.length) {
        setCurrentPosition(Math.max(0, newWaypoints.length - 1));
      }
    }
  };

  const handlePlayPath = () => {
    if (waypoints.length === 0 || !connected) return;

    setIsPlaying(true);
    setCurrentPosition(0);

    let index = 0;
    playIntervalRef.current = setInterval(() => {
      if (index >= waypoints.length) {
        handleStop();
        return;
      }

      const wp = waypoints[index];
      const emulator = gpsEmulatorRef.current;

      // Calculate course to next waypoint
      let course = 0;
      if (index < waypoints.length - 1) {
        const nextWp = waypoints[index + 1];
        course = calculateCourse(wp.lat, wp.lng, nextWp.lat, nextWp.lng);
      }

      emulator.setPosition(wp.lat, wp.lng, speed, course);
      const sentences = emulator.generateAllSentences();
      sendNmeaSentences(sentences);

      setCurrentPosition(index);
      index++;
    }, 1000);
  };

  const handleStop = () => {
    if (playIntervalRef.current) {
      clearInterval(playIntervalRef.current);
      playIntervalRef.current = null;
    }
    setIsPlaying(false);
  };

  const handleWaypointClick = (index) => {
    if (isPlaying || !connected) return;

    const wp = waypoints[index];
    const emulator = gpsEmulatorRef.current;

    let course = 0;
    if (index < waypoints.length - 1) {
      const nextWp = waypoints[index + 1];
      course = calculateCourse(wp.lat, wp.lng, nextWp.lat, nextWp.lng);
    }

    emulator.setPosition(wp.lat, wp.lng, speed, course);
    const sentences = emulator.generateAllSentences();
    sendNmeaSentences(sentences);

    setCurrentPosition(index);
  };

  const exportPath = () => {
    const pathData = {
      waypoints: waypoints.map(wp => ({
        latitude: wp.lat,
        longitude: wp.lng
      })),
      speed_m_s: speed,
      created: new Date().toISOString()
    };

    const json = JSON.stringify(pathData, null, 2);
    const blob = new Blob([json], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `gps_path_${Date.now()}.json`;
    a.click();
    URL.revokeObjectURL(url);
  };

  const importPath = (event) => {
    const file = event.target.files[0];
    if (!file) return;

    const reader = new FileReader();
    reader.onload = (e) => {
      try {
        const data = JSON.parse(e.target.result);
        if (data.waypoints) {
          const importedWaypoints = data.waypoints.map(wp => ({
            lat: wp.latitude || wp.lat,
            lng: wp.longitude || wp.lng || wp.lon,
            id: Date.now() + Math.random()
          }));
          setWaypoints(importedWaypoints);
          if (data.speed_m_s) {
            setSpeed(data.speed_m_s);
          }
        }
      } catch (error) {
        console.error('Error importing path:', error);
        alert('Error importing path file');
      }
    };
    reader.readAsText(file);
  };

  return (
    <div className="map-editor">
      <div className="map-controls">
        <h3>🗺️ GPS Path Editor</h3>

        <div className="form-group">
          <label>Speed (m/s):</label>
          <input
            type="number"
            value={speed}
            onChange={(e) => setSpeed(parseFloat(e.target.value) || 0)}
            step="0.5"
            min="0"
            max="50"
            disabled={isPlaying}
          />
          <span className="unit">({(speed * 3.6).toFixed(1)} km/h)</span>
        </div>

        <div className="button-group">
          <button onClick={handlePlayPath} disabled={isPlaying || waypoints.length === 0 || !connected}>
            ▶️ Play
          </button>
          <button onClick={handleStop} disabled={!isPlaying}>
            ⏹️ Stop
          </button>
          <button onClick={removeLast} disabled={waypoints.length === 0 || isPlaying}>
            ← Remove
          </button>
          <button onClick={clearPath} disabled={waypoints.length === 0 || isPlaying}>
            🗑️ Clear
          </button>
        </div>

        <div className="button-group">
          <button onClick={exportPath} disabled={waypoints.length === 0}>
            💾 Export
          </button>
          <label className="btn-secondary">
            📁 Import
            <input
              type="file"
              accept=".json"
              onChange={importPath}
              style={{ display: 'none' }}
              disabled={isPlaying}
            />
          </label>
        </div>

        <div className="waypoint-list">
          <h4>Waypoints ({waypoints.length})</h4>
          <div className="waypoint-scroll">
            {waypoints.map((wp, idx) => (
              <div
                key={wp.id}
                className={`waypoint-item ${idx === currentPosition && isPlaying ? 'active' : ''}`}
                onClick={() => handleWaypointClick(idx)}
              >
                <span className="wp-index">{idx + 1}</span>
                <span className="wp-coords">
                  {wp.lat.toFixed(6)}, {wp.lng.toFixed(6)}
                </span>
              </div>
            ))}
          </div>
        </div>

        <div className="instructions">
          <p>💡 Click map to add waypoints</p>
          <p>🎯 Click waypoint to send position</p>
          <p>🚀 Play sends waypoints sequentially</p>
        </div>
      </div>
      <div className="map-container-wrapper">
        <MapContainer
          center={[30.0444, 31.2357]}
          zoom={13}
          style={{ height: '500px', width: '100%' }}
        >
          <TileLayer
            attribution='&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a>'
            url="https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png"
          />
          <MapClickHandler onMapClick={handleMapClick} />
          {waypoints.map((wp, idx) => (
            <Marker
              key={wp.id}
              position={[wp.lat, wp.lng]}
              icon={idx === currentPosition && isPlaying ? greenIcon : defaultIcon}
            />
          ))}
          {waypoints.length > 1 && (
            <Polyline
              positions={waypoints.map(wp => [wp.lat, wp.lng])}
              color="blue"
              weight={4}
              opacity={0.7}
            />
          )}
        </MapContainer>
      </div>
    </div>
  );
}
export default MapEditor;