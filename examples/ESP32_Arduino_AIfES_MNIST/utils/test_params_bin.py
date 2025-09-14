#!/usr/bin/env python3
import torch
import torch.nn as nn
import torch.nn.functional as F
from torchvision import datasets
from torchvision.transforms import ToTensor
import numpy as np

# ------------------ Configuration ------------------
BATCH_SIZE = 100
NUM_CLASSES = 10

# ------------------ Load MNIST ------------------
transform = ToTensor()
full_test = datasets.MNIST(root="data", train=False, transform=transform, download=True)

# ------------------ Custom Dataset ------------------
class CustomMNIST(torch.utils.data.Dataset):
    def __init__(self, data, targets):
        self.data = data
        self.targets = targets

    def __len__(self):
        return len(self.data)

    def __getitem__(self, idx):
        img = self.data[idx].astype(np.float32) / 255.0
        img = (img - 0.1307) / 0.3081
        img = torch.tensor(img).unsqueeze(0)  # [1,28,28]
        label = torch.tensor(self.targets[idx], dtype=torch.long)
        return img, label

test_dataset = CustomMNIST(full_test.data.numpy(), full_test.targets.numpy())
test_loader = torch.utils.data.DataLoader(test_dataset, batch_size=BATCH_SIZE, shuffle=False, num_workers=1)

# ------------------ Lightweight CNN model ------------------
class CNN(nn.Module):
    def __init__(self):
        super().__init__()
        self.conv1 = nn.Conv2d(1, 4, kernel_size=3, stride=1, padding=1)   # 1→4
        self.pool1 = nn.MaxPool2d(2, 2)
        self.conv2 = nn.Conv2d(4, 8, kernel_size=3, stride=1, padding=1)   # 4→8
        self.pool2 = nn.MaxPool2d(2, 2)
        self.fc1 = nn.Linear(8*7*7, 32)  # smaller dense
        self.fc2 = nn.Linear(32, NUM_CLASSES)

    def forward(self, x):
        x = F.relu(self.pool1(self.conv1(x)))
        x = F.relu(self.pool2(self.conv2(x)))
        x = x.view(-1, 8*7*7)
        x = F.relu(self.fc1(x))
        return self.fc2(x)

# ------------------ Load parameters from binary ------------------
def load_params_bin():
    model = CNN()
    with open("params.bin", "rb") as f:
        for name, param in model.named_parameters():
            size = param.numel()
            arr = np.fromfile(f, dtype=np.float32, count=size)
            if param.ndim == 2:
                arr = arr.reshape(param.shape[1], param.shape[0]).T
            else:
                arr = arr.reshape(param.shape)
            param.data.copy_(torch.from_numpy(arr))
            print(f"Loaded {name}, shape={arr.shape}")
    return model

# ------------------ Test ------------------
def test():
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    model = load_params_bin().to(device)
    model.eval()
    correct = 0
    with torch.no_grad():
        for data, target in test_loader:
            data, target = data.to(device), target.to(device)
            output = model(data)
            pred = output.argmax(dim=1)
            correct += pred.eq(target).sum().item()
    acc = 100.0 * correct / len(test_loader.dataset)
    print(f"Test Accuracy: {correct}/{len(test_loader.dataset)} ({acc:.2f}%)")

if __name__ == "__main__":
    test()
