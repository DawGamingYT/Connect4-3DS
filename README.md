# 🔴🟡 Connect4-3DS

🎮 **Platform:** Nintendo 3DS / 2DS | 💻 **Language:** C / citro2d | 📦 **Format:** `.cia`

**Connect4-3DS** is an online Wi-Fi and solo Connect 4 game for the Nintendo 3DS. Challenge a smart AI bot offline or connect over Wi-Fi to play against real opponents in real time!

---

## ✨ Features

* **Online Wi-Fi Multiplayer:** Connects to `irc.libera.chat` (`#connect4-3ds`) to match and play with another 3DS console or PC/mobile player in real time.
* **Solo Mode (`VS BOT`):** Smart built-in AI that blocks your winning lines and plans its own 4-in-a-row attacks.
* **Dual-Screen Controls:** Tap any of the 7 columns on the touch screen (`320×240`) or use the D-Pad + `A` button while watching the board on the top screen (`400×240`).
* **Custom Pixel Art Icon & Banner** on the 3DS HOME Menu.
* Runs smoothly at **60 FPS** on both Old 3DS/2DS and New 3DS/2DS.

---

## 🎮 Controls

| Input | Action |
| :--- | :--- |
| **Touch Columns (1–7)** | Drop your red disc directly into that column |
| **D-Pad (⬅️ / ➡️) + A** | Move selector and drop your disc |
| **REMATCH** (Touch) | Start a new round immediately |
| **MENU** (Touch) | Return to the mode selection screen |
| **Start** | Exit to HOME Menu |

---

## 📥 Installation (Nintendo 3DS with Luma3DS)

### Option A: Wireless Install via QR Code (FBI)
1. Ensure your 3DS is connected to Wi-Fi and open **FBI**.
2. Go to **Remote Install** > **Scan QR Code**.
3. Scan the QR code below (or from the **[Releases](../../releases/latest)** page) and confirm installation:

![FBI QR Code](../../releases/download/latest/qr.png)

### Option B: Manual Install via SD Card
1. Go to the **[Releases](../../releases/latest)** page and download **`Connect4-3DS.cia`**.
2. Copy **`Connect4-3DS.cia`** to your 3DS SD card (e.g. inside the `cias/` folder).
3. Open **FBI** on your 3DS, navigate to `SD` > `cias/`, select **`Connect4-3DS.cia`**, and choose **Install and delete CIA**.

---

## 🛠️ Automated Cloud Build
Every commit automatically compiles the `.cia` file, custom Connect 4 icon & banner, and QR code using **GitHub Actions**, **devkitARM**, **citro2d**, **bannertool**, and **makerom**.
