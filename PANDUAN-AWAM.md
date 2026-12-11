# Panduan Awam — HWID Spoofer

Panduan ini ditulis untuk kamu yang belum paham teknis. Dibaca dari atas ke
bawah, pelan-pelan. Tidak perlu latar belakang programming.

---

## 1. Ini alat apa, sih?

Bayangkan komputermu punya banyak **"nomor KTP"** yang menempel di dalamnya.
Bukan satu, tapi puluhan: nomor di hardisk, di motherboard, di kartu jaringan,
di chip keamanan, sampai catatan-catatan kecil yang disimpan Windows tentang
alat-alat yang pernah kamu colok.

Banyak program — terutama **anti-cheat game, sistem lisensi/DRM, dan platform
yang mem-banned perangkat** — diam-diam mencatat kumpulan nomor ini. Gabungan
semua nomor itu disebut **HWID** (Hardware ID), alias "sidik jari" komputermu.

Kalau komputermu kena ban, yang diban sebenarnya bukan akunmu saja, tapi
**sidik jari komputermu**. Mau ganti akun pun percuma, karena nomor-nomornya
masih sama.

**HWID Spoofer** bertugas mengganti nomor-nomor itu dengan nomor acak yang baru,
sehingga komputermu "terlihat seperti komputer yang berbeda". Kata *spoof*
artinya "memalsukan / menyamar".

> **Penting:** alat ini **tidak merusak hardware**. Ia tidak menulis permanen ke
> chip. Ia hanya **mengganti nilai yang dibaca software**, dan semuanya bisa
> dikembalikan lagi (ada fitur backup/restore).

---

## 2. Kenapa triknya bisa berhasil?

Kunci untuk memahami ini cuma satu kalimat:

> **Program tidak membaca hardware secara langsung. Program selalu "bertanya"
> dulu ke Windows. Spoofer berdiri di tengah-tengah dan mengubah jawabannya.**

Analoginya seperti ini. Misal anti-cheat mau tahu serial hardiskmu. Dia tidak
membongkar casing dan membaca stiker di hardisk. Dia **bertanya ke Windows**:
"Hei, serial hardisk berapa?"

Nah, spoofer menyisipkan diri di jalur pertanyaan itu. Jadi alurnya berubah:

```
TANPA spoofer:
  Anti-cheat  --tanya-->  Windows  -->  "Serial: ABC123"  (asli)

DENGAN spoofer:
  Anti-cheat  --tanya-->  [SPOOFER]  -->  Windows
                               |
                               v
                          mengganti jawaban
                               |
                               v
  Anti-cheat  <--jawab--  "Serial: XY9Z88"  (palsu, tapi konsisten)
```

Anti-cheat tidak sadar ada yang mencegat. Dari sudut pandangnya, serial hardisk
memang XY9Z88. Itulah kenapa triknya berhasil: **kita tidak mengubah hardware,
kita mengubah apa yang didengar si penanya.**

Untuk nomor-nomor yang memang tersimpan sebagai catatan (bukan ditanyakan
real-time), seperti catatan di registry atau log Windows, spoofer langsung
**menimpa catatannya** dengan nilai baru.

### Soal "seed" (biji acak)

Angka palsu tidak boleh ngawur berubah tiap detik — nanti malah mencurigakan.
Jadi spoofer membuat satu **seed**: ibarat satu benih acak. Dari benih itu,
semua nomor palsu dihitung dan dibuat **konsisten** selama komputer menyala.
Kalau kamu mau identitas baru lagi, kamu minta benih baru (perintah `--reseed`),
lalu nomor-nomornya berubah semua secara serempak.

---

## 3. Alat ini terdiri dari 4 "lapisan"

Nomor-nomor identitas itu berada di tempat yang berbeda-beda. Ada yang gampang
dijangkau, ada yang dalam sekali (di dalam firmware). Karena itu alat ini dibagi
jadi 4 bagian, masing-masing menangani "kedalaman" yang berbeda.

Dari yang paling mudah ke paling dalam:

| Lapisan | Nama folder | Menangani apa | Perlu dibangun dulu? |
|--------|-------------|---------------|----------------------|
| 1. Paling mudah | `core/` (PowerShell) | Catatan di Windows: registry, MAC address, log, cache, token akun | **Tidak.** Langsung jalan |
| 2. Penyimpanan | `cli/` (`spoofer.exe`) | Serial SSD/HDD, GUID partisi, data boot | Ya (compile) |
| 3. Paling dalam | `driver/` (`spoofer.sys`) | Firmware: SMBIOS, UEFI, TPM, GPU, RAM, USB, dll | Ya (perlu tools khusus WDK) |
| 4. Pembantu | `loader/` (`loader.exe`) | Bertugas memuat lapisan 3 ke dalam Windows | Ya (compile) |

Kabar baiknya: **lapisan 1 saja sudah menutupi banyak hal**, dan tidak perlu
compile apa-apa. Buat kebanyakan orang, itu sudah cukup sebagai titik awal.

Semakin dalam lapisannya, semakin lengkap penyamarannya, tapi semakin ribet
menyiapkannya (butuh compile, bahkan reboot khusus untuk driver).

---

## 4. Cara mengoperasikan

> **Syarat wajib:** semua dijalankan **sebagai Administrator**, di **Windows 10
> (versi 1903 ke atas) atau Windows 11, 64-bit**. Tanpa hak Administrator, alat
> ini tidak bisa menyentuh nomor-nomor tadi.
>
> Cara buka sebagai Administrator: klik kanan **PowerShell** atau **Command
> Prompt** → **Run as administrator**.

### Peta keputusan: saya harus pilih yang mana?

```
                 Mulai di sini
                      |
                      v
        Kamu baru pertama kali / tidak mau ribet?
                      |
         +------------+------------+
         | YA                      | TIDAK
         v                         v
     PILIHAN A              Mau pilih sendiri target
  (PowerShell saja,         satu per satu lewat menu?
   tanpa compile)                  |
                          +--------+--------+
                          | YA              | TIDAK, mau selengkap mungkin
                          v                 v
                      PILIHAN B         PILIHAN C
                   (menu interaktif)  (semua 4 lapisan,
                                       butuh driver + reboot)
```

### Pilihan A — Paling gampang (cuma lapisan 1, tanpa compile)

Ini yang paling disarankan kalau kamu baru mulai. Tidak perlu install tools
apa-apa.

**Langkah demi langkah:**

```
  [ Langkah 1 ]
  Klik kanan PowerShell  -->  "Run as administrator"
        |
        v
  [ Langkah 2 ]
  Ketik:  cd hwid-spoofer
  (masuk ke folder alat)
        |
        v
  [ Langkah 3 ]
  Ketik:  Import-Module .\core\Spoofer.psm1
  (memuat kotak perkakas)
        |
        v
  [ Langkah 4 ]
  Ketik:  Invoke-FullSpoof
  (tombol "kerjakan semua")
        |
        v
  [ SELESAI ]  Registry, MAC, log, cache, token akun
               sudah diganti / dibersihkan.
```

```powershell
# Buka PowerShell sebagai Administrator, lalu:
cd hwid-spoofer
Import-Module .\core\Spoofer.psm1
Invoke-FullSpoof
```

Penjelasan tiap baris:
- `cd hwid-spoofer` — masuk ke folder alat ini.
- `Import-Module ...` — memuat "kotak perkakas" PowerShell-nya ke dalam sesi.
- `Invoke-FullSpoof` — tombol "kerjakan semua" untuk lapisan 1.

Selesai. Registry, MAC, log, cache, dan token akun sudah diganti/dibersihkan.

### Pilihan B — Mode menu interaktif (butuh compile `cli/` dulu)

Kalau kamu sudah meng-compile `spoofer.exe`, ada tampilan menu layar penuh untuk
menyalakan/mematikan tiap target satu per satu:

```
spoofer.exe --tui
```

Cocok kalau kamu tidak mau menggebyah semua, tapi memilih sendiri mana yang
diganti.

### Pilihan C — Lengkap, semua 4 lapisan

Ini paling kuat tapi paling ribet. Garis besarnya (detail compile ada di
`README.md` bagian *Building*):

1. **Compile** `cli/`, `loader/`, dan `driver/` (yang `driver/` butuh tools WDK).
2. **Aktifkan test signing** supaya Windows mau memuat driver, lalu **reboot**:
   ```
   loader.exe --enable-testsign
   ```
3. **Setelah reboot**, jalankan berurutan:
   ```
   loader.exe --reseed                 # bikin identitas acak baru
   loader.exe --load spoofer.sys        # muat driver (lapisan terdalam)
   spoofer.exe --all                    # spoof penyimpanan + otomatis panggil lapisan 1
   ```

Urutannya penting: **benih acak dulu → driver dimuat → baru dijalankan.**

**Langkah demi langkah (Pilihan C):**

```
  [ 1 ] COMPILE
        Build cli/, loader/, driver/
        (driver/ butuh Developer Command Prompt VS 2022 + WDK)
        |
        v
  [ 2 ] IZINKAN DRIVER
        loader.exe --enable-testsign
        |
        v
  [ 3 ] REBOOT  <-- WAJIB. Komputer restart dulu.
        |
        v   (setelah nyala lagi, buka terminal Administrator)
        |
  [ 4 ] BENIH ACAK
        loader.exe --reseed
        (bikin satu identitas acak baru untuk semua nomor)
        |
        v
  [ 5 ] MUAT DRIVER
        loader.exe --load spoofer.sys
        (lapisan terdalam mulai mencegat pertanyaan firmware)
        |
        v
  [ 6 ] JALANKAN
        spoofer.exe --all
        (spoof penyimpanan + otomatis panggil lapisan PowerShell)
        |
        v
  [ SELESAI ]  Keempat lapisan aktif. Komputer tampil
               sebagai "perangkat berbeda".
```

---

## 5. Kalau ada yang salah: Backup & Restore

Sebelum mengubah apa pun, idealnya kamu **mencadangkan** nilai lama dulu, supaya
bisa dikembalikan. Alat ini menyediakannya:

- `backup.bat` / `Backup.ps1` — menyimpan nilai-nilai asli komputermu.
- `toggle.bat` — menyalakan/mematikan spoofing.

Jadi kalau sesuatu terasa aneh setelah spoofing, kamu punya jalan pulang.

**Urutan yang aman (diagram):**

```
  [ 1 ] BACKUP DULU
        Jalankan backup.bat  -->  nilai asli tersimpan
        |
        v
  [ 2 ] SPOOF
        Jalankan Pilihan A / B / C
        |
        v
  [ 3 ] PAKAI & AMATI
        Ada yang aneh?
        |
   +----+----+
   | TIDAK   | YA
   v         v
 Selesai   RESTORE
           Jalankan toggle.bat / restore
           -->  nilai asli kembali
```

---

## 6. Ringkasan satu paragraf

Komputermu punya banyak "nomor KTP" yang dibaca software untuk mengenalinya.
Program tidak membaca hardware langsung — ia bertanya ke Windows. HWID Spoofer
menyelipkan diri di jalur tanya-jawab itu dan mengganti jawabannya dengan nomor
acak (dibuat dari satu "benih" agar konsisten), atau menimpa catatan yang
tersimpan. Hardware tidak dirusak, dan semua bisa dikembalikan. Mulailah dari
**Pilihan A** (lapisan PowerShell) karena paling aman dan tanpa compile; naik ke
driver hanya kalau kamu butuh penyamaran paling dalam.

---

## 7. Catatan penting

- Pakai alat ini hanya pada komputer **milikmu sendiri** dan untuk keperluan
  yang **sah** (riset keamanan, menguji sistemmu, privasi pribadi). Memakainya
  untuk mengakali ban di layanan orang lain bisa melanggar aturan layanan
  tersebut.
- Selalu **backup dulu** sebelum menjalankan.
- Lapisan driver menyentuh bagian paling dalam Windows; salah langkah bisa
  bikin sistem tidak stabil. Kalau ragu, cukup di **Pilihan A**.
```

