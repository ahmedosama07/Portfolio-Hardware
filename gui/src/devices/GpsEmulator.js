/**
 * GPS Emulator - Generates TinyGPS++ compatible NMEA sentences
 * Supports GGA, RMC, GSA, GSV, VTG sentences
 */
class GpsEmulator {
  constructor() {
    this.position = {
      latitude: 30.0444,  // Cairo default
      longitude: 31.2357,
      altitude: 100.0,
      speed: 0.0,  // m/s
      course: 0.0, // degrees
    };
    
    this.satellites = {
      count: 8,
      hdop: 1.2,
      vdop: 1.8,
      pdop: 2.1
    };
    
    this.isRunning = false;
    this.updateInterval = null;
    this.updateRate = 1000; // ms
  }

  /**
   * Calculate NMEA checksum
   */
  calculateChecksum(sentence) {
    let checksum = 0;
    // Skip the $ and calculate XOR of all characters until *
    for (let i = 1; i < sentence.length; i++) {
      if (sentence[i] === '*') break;
      checksum ^= sentence.charCodeAt(i);
    }
    return checksum.toString(16).toUpperCase().padStart(2, '0');
  }

  /**
   * Convert decimal degrees to NMEA format (DDMM.MMMM)
   */
  toNmeaLatitude(decimalDegrees) {
    const absLat = Math.abs(decimalDegrees);
    const degrees = Math.floor(absLat);
    const minutes = (absLat - degrees) * 60;
    const hemisphere = decimalDegrees >= 0 ? 'N' : 'S';
    
    const nmeaLat = `${degrees.toString().padStart(2, '0')}${minutes.toFixed(5).padStart(8, '0')}`;
    return { value: nmeaLat, hemisphere };
  }

  /**
   * Convert decimal degrees to NMEA format (DDDMM.MMMM)
   */
  toNmeaLongitude(decimalDegrees) {
    const absLon = Math.abs(decimalDegrees);
    const degrees = Math.floor(absLon);
    const minutes = (absLon - degrees) * 60;
    const hemisphere = decimalDegrees >= 0 ? 'E' : 'W';
    
    const nmeaLon = `${degrees.toString().padStart(3, '0')}${minutes.toFixed(5).padStart(8, '0')}`;
    return { value: nmeaLon, hemisphere };
  }

  /**
   * Get current UTC time in HHMMSS.SS format
   */
  getUtcTime() {
    const now = new Date();
    const hours = now.getUTCHours().toString().padStart(2, '0');
    const minutes = now.getUTCMinutes().toString().padStart(2, '0');
    const seconds = now.getUTCSeconds().toString().padStart(2, '0');
    const milliseconds = Math.floor(now.getUTCMilliseconds() / 10).toString().padStart(2, '0');
    return `${hours}${minutes}${seconds}.${milliseconds}`;
  }

  /**
   * Get current UTC date in DDMMYY format
   */
  getUtcDate() {
    const now = new Date();
    const day = now.getUTCDate().toString().padStart(2, '0');
    const month = (now.getUTCMonth() + 1).toString().padStart(2, '0');
    const year = now.getUTCFullYear().toString().slice(-2);
    return `${day}${month}${year}`;
  }

  /**
   * Generate GPGGA sentence - Global Positioning System Fix Data
   */
  generateGGA() {
    const time = this.getUtcTime();
    const lat = this.toNmeaLatitude(this.position.latitude);
    const lon = this.toNmeaLongitude(this.position.longitude);
    
    const sentence = `$GPGGA,${time},${lat.value},${lat.hemisphere},${lon.value},${lon.hemisphere},1,${this.satellites.count.toString().padStart(2, '0')},${this.satellites.hdop.toFixed(1)},${this.position.altitude.toFixed(1)},M,50.0,M,,`;
    
    const checksum = this.calculateChecksum(sentence);
    return `${sentence}*${checksum}`;
  }

  /**
   * Generate GPRMC sentence - Recommended Minimum Navigation Information
   */
  generateRMC() {
    const time = this.getUtcTime();
    const date = this.getUtcDate();
    const lat = this.toNmeaLatitude(this.position.latitude);
    const lon = this.toNmeaLongitude(this.position.longitude);
    
    // Convert m/s to knots (1 m/s = 1.94384 knots)
    const speedKnots = (this.position.speed * 1.94384).toFixed(2);
    const course = this.position.course.toFixed(1);
    
    const sentence = `$GPRMC,${time},A,${lat.value},${lat.hemisphere},${lon.value},${lon.hemisphere},${speedKnots},${course},${date},,`;
    
    const checksum = this.calculateChecksum(sentence);
    return `${sentence}*${checksum}`;
  }

  /**
   * Generate GPGSA sentence - GPS DOP and Active Satellites
   */
  generateGSA() {
    // Mode: A=automatic, 3=3D fix
    // Satellite IDs 01-12
    const satellites = Array.from({length: 12}, (_, i) => (i + 1).toString().padStart(2, '0')).join(',');
    
    const sentence = `$GPGSA,A,3,${satellites},${this.satellites.pdop.toFixed(1)},${this.satellites.hdop.toFixed(1)},${this.satellites.vdop.toFixed(1)}`;
    
    const checksum = this.calculateChecksum(sentence);
    return `${sentence}*${checksum}`;
  }

  /**
   * Generate GPGSV sentence - GPS Satellites in View
   * Simplified version - shows 8 satellites in 2 messages
   */
  generateGSV() {
    // Message 1 of 2
    const sentence1 = `$GPGSV,2,1,08,01,40,083,46,02,17,308,41,03,07,344,39,04,11,088,42`;
    const checksum1 = this.calculateChecksum(sentence1);
    
    // Message 2 of 2
    const sentence2 = `$GPGSV,2,2,08,05,25,045,38,06,35,125,43,07,22,220,37,08,15,315,40`;
    const checksum2 = this.calculateChecksum(sentence2);
    
    return [
      `${sentence1}*${checksum1}`,
      `${sentence2}*${checksum2}`
    ];
  }

  /**
   * Generate GPVTG sentence - Course Over Ground and Ground Speed
   */
  generateVTG() {
    const speedKnots = (this.position.speed * 1.94384).toFixed(1);
    const speedKmh = (this.position.speed * 3.6).toFixed(1);
    const course = this.position.course.toFixed(1);
    
    const sentence = `$GPVTG,${course},T,,M,${speedKnots},N,${speedKmh},K,A`;
    
    const checksum = this.calculateChecksum(sentence);
    return `${sentence}*${checksum}`;
  }

  /**
   * Generate all NMEA sentences for current position
   */
  generateAllSentences() {
    const sentences = [
      this.generateGGA(),
      this.generateRMC(),
      this.generateGSA(),
      ...this.generateGSV(),
      this.generateVTG()
    ];
    
    return sentences;
  }

  /**
   * Update position
   */
  setPosition(latitude, longitude, speed = null, course = null, altitude = null) {
    this.position.latitude = latitude;
    this.position.longitude = longitude;
    
    if (speed !== null) this.position.speed = speed;
    if (course !== null) this.position.course = course;
    if (altitude !== null) this.position.altitude = altitude;
  }

  /**
   * Update satellite info
   */
  setSatellites(count, hdop = null, vdop = null, pdop = null) {
    this.satellites.count = count;
    if (hdop !== null) this.satellites.hdop = hdop;
    if (vdop !== null) this.satellites.vdop = vdop;
    if (pdop !== null) this.satellites.pdop = pdop;
  }

  /**
   * Set update rate
   */
  setUpdateRate(milliseconds) {
    this.updateRate = milliseconds;
    if (this.isRunning) {
      this.stop();
      this.start();
    }
  }

  /**
   * Start periodic NMEA generation
   */
  start(onSentences) {
    if (this.isRunning) return;
    
    this.isRunning = true;
    this.updateInterval = setInterval(() => {
      const sentences = this.generateAllSentences();
      if (onSentences) {
        onSentences(sentences);
      }
    }, this.updateRate);
  }

  /**
   * Stop NMEA generation
   */
  stop() {
    if (this.updateInterval) {
      clearInterval(this.updateInterval);
      this.updateInterval = null;
    }
    this.isRunning = false;
  }

  /**
   * Get current state
   */
  getState() {
    return {
      position: { ...this.position },
      satellites: { ...this.satellites },
      isRunning: this.isRunning,
      updateRate: this.updateRate
    };
  }
}

export default GpsEmulator;