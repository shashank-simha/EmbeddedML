const char* html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta http-equiv="Content-Security-Policy" content="default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data:;">
<style>
  body { font-family: Arial, sans-serif; margin: 20px; }
  h1 { margin-bottom: 20px; }
  .controls { display: flex; gap: 10px; margin-bottom: 20px; flex-wrap: wrap; }
  .controls button, .controls input[type='file'] { padding: 10px 15px; font-size: 16px; cursor: pointer; }
  #uploadedCanvas { border: 1px solid #000; width: 280px; height: 280px; image-rendering: pixelated; }
</style>
</head>
<body>
<h1>ESP32 Control Panel</h1>
<div class="controls">
  <input type="file" id="image" accept="image/bmp">
  <button onclick="uploadImage()">Upload Image</button>
  <button onclick='fetch("/action?name=Train")'>Train</button>
  <button onclick='fetch("/action?name=Test")'>Test</button>
  <button onclick='fetch("/action?name=Infer")'>Infer</button>
</div>
<canvas id="uploadedCanvas"></canvas>
<script>
async function uploadImage() {
  const fileInput = document.getElementById('image');
  const file = fileInput.files[0];
  if (!file) {
    console.error('No file selected');
    return;
  }

  const formData = new FormData();
  formData.append('image', file);

  // Convert to data URL for canvas display
  const reader = new FileReader();
  reader.onload = function(event) {
    const canvas = document.getElementById('uploadedCanvas');
    const ctx = canvas.getContext('2d');
    const img = new Image();
    img.onload = function() {
      ctx.clearRect(0, 0, canvas.width, canvas.height);
      ctx.drawImage(img, 0, 0, canvas.width, canvas.height);
    };
    img.src = event.target.result;
  };
  reader.readAsDataURL(file);

  try {
    const response = await fetch('/upload', { method: 'POST', body: formData });
    if (response.ok) {
      console.log('Upload completed');
    } else {
      console.error('Upload failed:', response.status);
    }
  } catch (error) {
    console.error('Upload error:', error);
  }
}
</script>
</body>
</html>
)rawliteral";
