# FraudShield database setup

## 1. Ubuntu server PC (once)
    sudo mkdir -p /opt/fraudshield && sudo cp server/fraudshield_server.py /opt/fraudshield/
    tailscale ip -4                      # note this 100.x.y.z address
    cd /opt/fraudshield
    FRAUDSHIELD_TOKEN=pickASecret python3 fraudshield_server.py
Test from your Windows PC: `curl http://100.x.y.z:8765/ping` -> `ok`

Run it permanently: edit `server/fraudshield.service` (set token, and User=youruser in place of %i),
then `sudo cp server/fraudshield.service /etc/systemd/system/ && sudo systemctl enable --now fraudshield`.
Data lives in `/opt/fraudshield/fraudshield.db` (back it up by copying this one file).

## 2. Windows PC
Copy `dbsync.hpp`, `gui.hpp`, `CMakeLists.txt`, `FraudShield.pro` over your project files, and put
`fraudshield_db.txt` next to `fraudshield_config.txt` with your Tailscale IP and token.
Rebuild (re-run CMake configure; Qt Network is now linked).

## 3. Use
Storage page -> "Save to DB" uploads accounts, transactions and alerts; "Load from DB" replaces the workspace with the server's data.
