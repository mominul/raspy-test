# P10 Display Controller - Pi 3B Dashboard

Web dashboard to control the Pico 2W P10 LED display via UART.

## Wiring (Pi 3B to Pico 2W)

| Pi 3B           | Pico 2W             |
|-----------------|---------------------|
| GPIO14 TXD (pin 8) | GP1 UART0 RX (pin 2) |
| GPIO15 RXD (pin 10) | GP0 UART0 TX (pin 1) |
| GND (pin 6)     | GND (pin 3)         |

Both are 3.3V logic. No level shifter needed.

## Pi 3B Setup

### 1. Disable serial console

```bash
sudo raspi-config
# Interface Options -> Serial Port
# Login shell over serial: No
# Serial port hardware enabled: Yes
sudo reboot
```

### 2. Install

```bash
cd pi3b-dashboard
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
```

### 3. Run

```bash
python app.py
```

Open `http://<pi-ip>:8080` in a browser.

### 4. Run as service (optional)

Create `/etc/systemd/system/p10-dashboard.service`:

```ini
[Unit]
Description=P10 Display Dashboard
After=network.target

[Service]
WorkingDirectory=/home/pi/pi3b-dashboard
ExecStart=/home/pi/pi3b-dashboard/venv/bin/python app.py
Restart=always
User=pi

[Install]
WantedBy=multi-user.target
```

```bash
sudo systemctl enable p10-dashboard
sudo systemctl start p10-dashboard
```

## Serial Protocol

Text-based, newline-delimited, pipe-separated: `CMD|ARG1|ARG2\n`

Baud rate: 115200

### Commands

- `PING` - health check (responds `PONG`)
- `QUERY` - get full state as JSON
- `TSTART|<group>` / `TSTOP|<group>` / `TRESET|<group>` - timer control
- `TSET|<group>|<seconds>` - set timer value
- `MSET|<group>|<value>` / `MINT|<group>|<ms>` - mark value/interval
- `MSTART|<group>` / `MSTOP|<group>` / `MRESET|<group>|<value>` - mark control
- `TITLE|<text>` - set marquee title (max 128 chars)
- `BRIGHT|<0-255>` - set brightness
- `CLEAR` - stop everything, clear display

Group: `0`, `1`, `2`, or `*` for all.
