#!/bin/bash
# Pacza Control Center — installer for Debian Trixie / KDE Plasma 6
set -e

echo "=== Pacza Control Center — instalacja ==="
echo ""

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

# 1. System dependencies
echo ">>> Instalowanie zależności systemowych..."
sudo apt install -y ddcutil i2c-tools cmake g++ pkg-config \
    qt6-base-dev libhidapi-dev pkexec

# 2. Kernel modules
echo ">>> Konfiguracja modułów kernela..."
echo "i2c-dev" | sudo tee /etc/modules-load.d/i2c.conf > /dev/null
sudo modprobe i2c-dev 2>/dev/null || true

# 3. Build & install binary
echo ">>> Budowanie i instalowanie binarki..."
if [ ! -f "$PROJECT_DIR/build/paczapanel" ]; then
    cmake -S "$PROJECT_DIR" -B "$PROJECT_DIR/build"
    cmake --build "$PROJECT_DIR/build" -j"$(nproc)"
fi
sudo install -m 755 "$PROJECT_DIR/build/paczapanel" /usr/local/bin/paczapanel

# 4. Sudoers rule (passwordless CLI access)
echo ">>> Instalowanie reguły sudoers..."
sudo cp "$PROJECT_DIR/install/pacza-sudoers" /etc/sudoers.d/pacza
sudo chmod 440 /etc/sudoers.d/pacza

# 5. udev rules (HID device access without root)
echo ">>> Instalowanie reguł udev (HID)..."
sudo cp "$PROJECT_DIR/install/99-pacza-hid.rules" /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger

# 6. Desktop file
echo ">>> Instalowanie wpisu w menu KDE..."
mkdir -p "$HOME/.local/share/applications"
cp "$PROJECT_DIR/paczapanel.desktop" "$HOME/.local/share/applications/"
update-desktop-database "$HOME/.local/share/applications/" 2>/dev/null || true
kbuildsycoca6 --noincremental 2>/dev/null || true

# 7. User groups
echo ">>> Dodawanie użytkownika do grup plugdev,i2c..."
sudo usermod -a -G plugdev,i2c "$USER" 2>/dev/null || true

echo ""
echo "=== Instalacja zakończona ==="
echo ""
echo "Uruchom:  paczapanel"
echo "Lub wyszukaj 'Pacza Control Center' w menu KDE."
echo ""
echo "UWAGA: Wyloguj się i zaloguj ponownie, aby grupa i2c zaczęła działać."
