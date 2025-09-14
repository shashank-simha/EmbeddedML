#include <time.h>
#include "WebLogger.h"

WebLogger::WebLogger(AsyncWebSocket& ws) : ws(ws) {}

void WebLogger::log(const String& message) {
  int start = 0;
  while (start < message.length()) {
    int newlinePos = message.indexOf('\n', start);
    String line;
    if (newlinePos == -1) {
      line = message.substring(start);
      start = message.length();
    } else {
      line = message.substring(start, newlinePos);
      start = newlinePos + 1;
    }

    // Only send non-empty lines
    if (line.length() > 0) {
      String timedMsg = getTimestamp() + line;
      ws.textAll(timedMsg);
    }
  }
}

String WebLogger::getLoggerUI() {
  return R"rawliteral(
  <div id='log-container' style='position: fixed; bottom: 0; left: 0; width: 100%; height: 200px; background: black; overflow: hidden;'>
    <div id='resize-handle' style='position: absolute; top: -8px; left: 0; width: 100%; height: 12px; background: #aaa; cursor: ns-resize; z-index: 10;'></div>
    <div id='log-header' style='position: absolute; top: 0; left: 0; width: 100%; background: #333; color: white; padding: 5px 10px; display: flex; justify-content: space-between; align-items: center;'>
      <span>WebLogger</span>
      <button id='autoscroll-btn' style='margin-right: 10px; padding: 5px 10px; font-size: 14px; cursor: pointer; border: 2px solid #ccc; border-radius: 4px; background: #28a745; color: white;'>↓ Autoscroll</button>
    </div>
    <pre id='log' style='color: white; font-family: monospace; padding: 10px; margin: 0; margin-top: 35px; height: calc(100% - 65px); overflow-y: auto; white-space: pre-wrap;'></pre>
    <div id='log-buffer' style='height: 30px; background: black;'></div>
  </div>
  <script>
  var ws = new WebSocket('ws://' + location.hostname + '/ws');
  var autoscrollEnabled = true;

  function toggleAutoscroll() {
    autoscrollEnabled = !autoscrollEnabled;
    var btn = document.getElementById('autoscroll-btn');
    btn.style.background = autoscrollEnabled ? '#28a745' : '#555';
    btn.style.borderColor = autoscrollEnabled ? '#28a745' : '#ccc';
    if (autoscrollEnabled) {
      requestAnimationFrame(() => {
        var log = document.getElementById('log');
        log.scrollTop = log.scrollHeight;
      });
    }
  }

  ws.onmessage = function(event) {
    var log = document.getElementById('log');
    log.innerHTML += event.data + '\n';
    if (autoscrollEnabled) {
      requestAnimationFrame(() => {
        log.scrollTop = log.scrollHeight;
      });
    }
  };

  document.getElementById('autoscroll-btn').addEventListener('click', toggleAutoscroll);

  // Resizable handle
  var container = document.getElementById('log-container');
  var handle = document.getElementById('resize-handle');
  var startY, startHeight;

  handle.addEventListener('mousedown', function(e) {
    e.preventDefault(); // Prevent text selection
    startY = e.clientY;
    startHeight = container.offsetHeight;
    document.addEventListener('mousemove', resize);
    document.addEventListener('mouseup', stopResize);
  });

  function resize(e) {
    var newHeight = startHeight + (startY - e.clientY); // Drag up to increase height
    if (newHeight >= 100 && newHeight <= window.innerHeight * 0.8) {
      container.style.height = newHeight + 'px';
    }
  }

  function stopResize() {
    document.removeEventListener('mousemove', resize);
    document.removeEventListener('mouseup', stopResize);
  }
  </script></body></html>)rawliteral";
}

String WebLogger::getTimestamp() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    // fallback to uptime if time not yet available
    unsigned long ms = millis();
    unsigned long seconds = ms / 1000;
    unsigned long minutes = seconds / 60;
    unsigned long hours = minutes / 60;
    seconds %= 60;
    minutes %= 60;
    return String(hours) + ":" + (minutes < 10 ? "0" : "") + String(minutes) + ":" + (seconds < 10 ? "0" : "") + String(seconds) + " -> ";
  }

  char buf[20];
  strftime(buf, sizeof(buf), "%H:%M:%S -> ", &timeinfo);
  return String(buf);
}
