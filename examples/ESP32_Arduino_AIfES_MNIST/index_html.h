const char* html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta http-equiv="Content-Security-Policy" content="default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data:;">
</head>
<body>
<h1>ESP32 Control Panel</h1>
<input type='file' id='image' accept='image/*'>
<button onclick='uploadImage()'>Upload Image</button>
<button onclick='fetch("/action?name=Train")'>Train</button>
<button onclick='fetch("/action?name=Test")'>Test</button>
<button onclick='fetch("/action?name=Infer")'>Infer</button>
<img id='uploadedImage' src='' style='display: none; max-width: 100%; margin-top: 10px;'>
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
  try {
    const response = await fetch('/upload', { method: 'POST', body: formData });
    if (response.ok) {
      const imgResponse = await fetch('/image?' + new Date().getTime());
      if (imgResponse.ok) {
        const imgData = await imgResponse.text();
        const img = document.getElementById('uploadedImage');
        img.src = 'data:image/jpeg;base64,' + imgData;
        img.style.display = 'block';
        console.log('Image loaded successfully');
      } else {
        console.error('Failed to load image:', imgResponse.status);
      }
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
