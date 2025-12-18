#pragma once

const char CONFIG_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Orion Energy Dashboard</title>
  <script src="https://cdn.jsdelivr.net/npm/chart.js@4.4.0/dist/chart.umd.min.js"></script>
  <style>
    * { margin: 0; padding: 0; box-sizing: border-box; }
    body {
      font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
      background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
      min-height: 100vh;
      padding: 20px;
    }
    .container {
      max-width: 1200px;
      margin: 0 auto;
    }
    .card {
      background: white;
      border-radius: 12px;
      padding: 24px;
      margin-bottom: 20px;
      box-shadow: 0 4px 6px rgba(0,0,0,0.1);
    }
    h1 {
      color: #2d3748;
      margin-bottom: 8px;
      font-size: 28px;
    }
    h2 {
      color: #4a5568;
      margin-bottom: 16px;
      font-size: 20px;
      border-bottom: 2px solid #e2e8f0;
      padding-bottom: 8px;
    }
    .info-grid {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
      gap: 16px;
      margin-top: 16px;
    }
    .info-item {
      background: #f7fafc;
      padding: 12px;
      border-radius: 8px;
      border-left: 4px solid #667eea;
    }
    .info-label {
      font-size: 12px;
      color: #718096;
      text-transform: uppercase;
      font-weight: 600;
      margin-bottom: 4px;
    }
    .info-value {
      font-size: 18px;
      color: #2d3748;
      font-weight: 500;
    }
    .status-badge {
      display: inline-block;
      padding: 4px 12px;
      border-radius: 12px;
      font-size: 12px;
      font-weight: 600;
    }
    .status-online {
      background: #c6f6d5;
      color: #22543d;
    }
    .log-container {
      max-height: 300px;
      overflow-y: auto;
      background: #1a202c;
      border-radius: 8px;
      padding: 16px;
      font-family: 'Courier New', monospace;
      font-size: 13px;
    }
    .log-entry {
      margin-bottom: 12px;
      padding: 8px;
      border-left: 3px solid #4299e1;
      background: #2d3748;
      border-radius: 4px;
    }
    .log-time {
      color: #90cdf4;
      font-weight: 600;
    }
    .log-success {
      color: #68d391;
    }
    .log-error {
      color: #fc8181;
      border-left-color: #fc8181;
    }
    .log-info {
      color: #cbd5e0;
    }
    .btn {
      background: #667eea;
      color: white;
      border: none;
      padding: 10px 20px;
      border-radius: 6px;
      cursor: pointer;
      font-size: 14px;
      font-weight: 600;
      transition: background 0.3s;
    }
    .btn:hover {
      background: #5a67d8;
    }
    .btn-danger {
      background: #f56565;
    }
    .btn-danger:hover {
      background: #e53e3e;
    }
    .header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 8px;
    }
    .refresh-indicator {
      font-size: 12px;
      color: #718096;
    }
    .chart-container {
      position: relative;
      height: 300px;
      margin-top: 16px;
    }
  </style>
</head>
<body>
  <div class="container">
    <div class="card">
      <div class="header">
        <div>
          <h1>%FW_NAME%</h1>
          <span class="status-badge status-online">● ONLINE</span>
        </div>
      </div>
      
      <div class="info-grid">
        <div class="info-item">
          <div class="info-label">Versión Firmware</div>
          <div class="info-value">%FW_VERSION%</div>
        </div>
        <div class="info-item">
          <div class="info-label">IP Address</div>
          <div class="info-value">%IP_ADDRESS%</div>
        </div>
        <div class="info-item">
          <div class="info-label">Device ID</div>
          <div class="info-value">%DEVICE_ID%</div>
        </div>
        <div class="info-item">
          <div class="info-label">Uptime</div>
          <div class="info-value" id="uptime">%UPTIME%</div>
        </div>
      </div>
    </div>

    <div class="card">
      <h2>⚡ Monitoreo de Tensión</h2>
      <div class="chart-container">
        <canvas id="voltageChart"></canvas>
      </div>
    </div>

    <div class="card">
      <h2>🔌 Monitoreo de Corriente</h2>
      <div class="chart-container">
        <canvas id="currentChart"></canvas>
      </div>
    </div>

    <div class="card">
      <h2>📊 Registro de Transmisiones API</h2>
      <div class="log-container" id="logContainer">
        %LOG_ENTRIES%
      </div>
      <div style="margin-top: 16px; display: flex; gap: 10px;">
        <button class="btn" onclick="location.reload()">🔄 Actualizar</button>
        <button class="btn btn-danger" onclick="clearLogs()">🗑️ Limpiar Logs</button>
        <button class="btn" onclick="changeWifi()">📶 Cambiar WiFi</button>
      </div>
    </div>
  </div>

  <script>
    const maxDataPoints = 30; // Mantener 30 puntos
    
    // Configuración común de gráficos
    const commonOptions = {
      responsive: true,
      maintainAspectRatio: false,
      interaction: { mode: 'index', intersect: false },
      scales: {
        x: { display: true, title: { display: true, text: 'Tiempo' } },
        y: { 
          beginAtZero: true, 
          display: true, 
          title: { display: true } 
        }
      }
    };

    // Inicializar Gráfico de Tensión
    const vCtx = document.getElementById('voltageChart').getContext('2d');
    const voltageChart = new Chart(vCtx, {
      type: 'line',
      data: {
        labels: [],
        datasets: [{
          label: 'Voltaje Uab (V)',
          data: [],
          borderColor: '#f59e0b',
          backgroundColor: 'rgba(245, 158, 11, 0.1)',
          tension: 0.4
        }]
      },
      options: {
        ...commonOptions,
        scales: {
          ...commonOptions.scales,
          y: { ...commonOptions.scales.y, title: { ...commonOptions.scales.y.title, text: 'Voltaje (V)' } }
        }
      }
    });

    // Inicializar Gráfico de Corriente
    const iCtx = document.getElementById('currentChart').getContext('2d');
    const currentChart = new Chart(iCtx, {
      type: 'line',
      data: {
        labels: [],
        datasets: [{
          label: 'Corriente Ia (A)',
          data: [],
          borderColor: '#3b82f6',
          backgroundColor: 'rgba(59, 130, 246, 0.1)',
          tension: 0.4
        }]
      },
      options: {
        ...commonOptions,
        scales: {
          ...commonOptions.scales,
          y: { ...commonOptions.scales.y, title: { ...commonOptions.scales.y.title, text: 'Corriente (A)' } }
        }
      }
    });
    
    // Actualizar datos del gráfico
    function updateChart() {
      fetch('/api/data')
        .then(response => response.json())
        .then(data => {
          const now = new Date();
          const timeLabel = now.toLocaleTimeString();
          
          [voltageChart, currentChart].forEach((chart, idx) => {
            const val = idx === 0 ? data.uab : data.ia;
            chart.data.labels.push(timeLabel);
            chart.data.datasets[0].data.push(val);
            
            if (chart.data.labels.length > maxDataPoints) {
              chart.data.labels.shift();
              chart.data.datasets[0].data.shift();
            }
            chart.update('none');
          });
        })
        .catch(err => console.error('Error fetching data:', err));
    }
    
    // Actualizar cada 5 segundos (sincronizado con lectura Modbus/Sensores)
    setInterval(updateChart, 5000);
    updateChart(); // Primera carga
    
    // Actualizar uptime y logs
    function updateStatus() {
      fetch('/api/status')
        .then(response => response.json())
        .then(data => {
          // Actualizar uptime
          document.getElementById('uptime').textContent = data.uptime;
          
          // Actualizar logs
          const logContainer = document.getElementById('logContainer');
          if (data.logsHtml) {
            logContainer.innerHTML = data.logsHtml;
            logContainer.scrollTop = logContainer.scrollHeight;
          }
        })
        .catch(err => console.error('Error fetching status:', err));
    }
    
    // Actualizar status cada 5 segundos
    setInterval(updateStatus, 5000);
    updateStatus(); // Primera carga
    
    function clearLogs() {
      if (confirm('¿Limpiar todos los logs?')) {
        fetch('/clear-logs').then(() => location.reload());
      }
    }
    
    function changeWifi() {
      if (confirm('¿Reiniciar y cambiar WiFi?')) {
        fetch('/change-wifi').then(() => alert('Reiniciando...'));
      }
    }
    
    // Auto-scroll al final del log
    const logContainer = document.getElementById('logContainer');
    if (logContainer) {
      logContainer.scrollTop = logContainer.scrollHeight;
    }
  </script>
</body>
</html>
)rawliteral";
