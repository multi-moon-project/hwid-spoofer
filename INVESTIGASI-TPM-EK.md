# Investigasi TPM EK: Catatan Perjalanan dan Temuan

Dokumen ini adalah **catatan handoff** dari satu sesi investigasi panjang tentang
mengganti TPM Endorsement Key (EK). Ditulis untuk **AI/sesi berikutnya** (dan
untuk pemilik repo) supaya tidak mengulang jalan buntu dan tidak mengulang
kesalahan analisis yang sama.

- Tanggal: 2026-12-12
- Konteks repo: `hwid-spoofer` (lihat [CLAUDE.md](CLAUDE.md),
  [PANDUAN-TPM-AWAM.md](PANDUAN-TPM-AWAM.md))
- Sifat kerja: hardware milik sendiri, dual-use. Semua perintah di sini publik
  (man page tpm2-tools). Baca bagian "Batas etika" sebelum melanjutkan.

> **Aturan baca untuk AI berikutnya:** bedakan dengan tegas mana yang TERBUKTI,
> mana INFERENSI, mana TIDAK DIKETAHUI. Di sesi ini beberapa klaim yang
> kedengaran pasti ternyata inferensi, dan pengguna (benar) menolaknya. Jangan
> menyajikan inferensi sebagai bukti. Percayai hasil tangan pengguna di hardware
> nyata di atas skeptisisme sumber sekunder.

---

## 1. Ringkasan eksekutif (TL;DR)

1. **`tpm2_changeeps` (Metode B) tidak bisa mengganti EK dari OS** di kedua board
   pengguna. Selalu gagal `0x9A2` (platform auth dikunci firmware). Ini TERBUKTI
   di hardware pengguna dan konsisten dengan pernyataan maintainer tpm2-tools.
2. **"Clear TPM" / `tpm2_clear` TIDAK mengganti EK.** Hanya meregenerasi seed
   storage. Ini sumber kebingungan terbesar.
3. **Metode A** (timpa handle `0x81010001`) tidak mengubah EK asli; ia menaruh
   kunci storage baru di laci tempat EK biasa duduk. Checker yang cuma membaca
   handle itu melihat nilai baru; EK turunan-EPS tidak berubah.
4. **`tpmGeneratedEPS=1` pada AMD fTPM adalah nilai default**, BUKAN bukti EK
   pernah diganti. Jangan pakai bit ini sebagai bukti perubahan di fTPM.
5. **Bukti satu-satunya bahwa EK benar-benar berubah** = sidik jari EK publik
   sebelum vs sesudah (`tpm2_createek` -> `tpm2_readpublic` -> `sha256`).
6. Pengguna punya bukti dari jasa pihak ketiga di board AMD (termasuk flash BIOS
   via AFUWINGUI). **Mekanisme persisnya tetap tidak diketahui** (firmware
   re-provision vs mod-sementara-lalu-changeeps). Bahkan "apakah EK benar-benar
   berubah" belum terukur.

---

## 2. Hardware yang terlibat

Dua mesin, keduanya motherboard ASRock dengan firmware TPM (bukan chip diskret).

### 2.1 Mesin AMD

- Motherboard: kelas ASRock B550 (image BIOS yang terlihat: `B550P4_4.00`,
  kemungkinan ASRock B550 Pro4).
- TPM: AMD fTPM (firmware fTPM 3.95 terlihat di layar BIOS Trusted Computing).
- Dari `tpm2_getcap properties-variable` (setelah dikerjakan jasa):
  - `tpmGeneratedEPS: 1`
  - `phEnable: 1`, `shEnable: 1`, `ehEnable: 1`, `phEnableNV: 1`
  - `TPM2_PT_MAX_AUTH_FAIL: 0x3`, `LOCKOUT_INTERVAL: 0x3E8`,
    `LOCKOUT_RECOVERY: 0x3E8`, `LOADED_CURVES: 0x3`

### 2.2 Mesin Intel

- Motherboard: ASRock Z790 Pro RS. CPU: Intel Core i7-13700KF.
- TPM: Intel PTT (vendor `INTC`). Sertifikat EK pabrik: Issuer
  `CN=CSME ADL PTT 01SVN` (rantai ke Intel On-Die CA / ODCA).
- Dari `tpm2_getcap properties-variable`:
  - `tpmGeneratedEPS: 0`
  - `phEnable: 1`, `shEnable: 1`, `ehEnable: 1`, `phEnableNV: 1`
  - `TPM2_PT_MAX_AUTH_FAIL: 0x20`, `LOCKOUT_INTERVAL: 0x1C20`,
    `LOCKOUT_RECOVERY: 0x15180`, `LOADED_CURVES: 0x4`

> **Catatan penting soal `tpmGeneratedEPS`:** AMD=1 dan Intel=0 BUKAN berarti AMD
> sudah diganti dan Intel belum. Itu perbedaan cara vendor melaporkan: AMD fTPM
> (berbasis reference implementation) meng-hardcode bit ke 1 ("EPS selalu dibuat
> TPM"); Intel PTT melaporkan 0. Jangan tarik kesimpulan perubahan dari sini.

### 2.3 Lingkungan OS

- Linux Mint (basis Ubuntu 24.04, `libc 2.39`), dijalankan dari live USB.
- `tpm2-tools 5.6-1build4`, `openssl`.
- Device TPM: `/dev/tpm0` (crw-rw---- root tss) dan `/dev/tpmrm0`
  (crw-rw---- tss tss). Semua perintah `tpm2_*` butuh `sudo` atau keanggotaan
  grup `tss`.

---

## 3. Konsep dasar TPM (grounding untuk AI berikutnya)

- **Hierarki TPM 2.0:** owner/storage (`-C o` = `TPM_RH_OWNER`), endorsement
  (`-C e` = `TPM_RH_ENDORSEMENT`), platform (`TPM_RH_PLATFORM`).
- **Benih (seeds):** SPS (Storage Primary Seed), EPS (Endorsement Primary Seed),
  PPS (Platform Primary Seed). Plus nilai proof: shProof, ehProof.
- **EK diturunkan dari EPS.** SRK dari SPS. Jadi mengubah EK = mengubah EPS.
- **Handle persisten:** `0x81010001` = RSA EK; `0x81010002` = ECC EK. Range
  storage/SRK mulai `0x81000000`.
- **Metode A (CLEAR):** `tpm2_clear` lalu `tpm2_createprimary -C o ...` lalu
  `tpm2_evictcontrol -C o -c <ctx> 0x81010001`. Menimpa handle `0x81010001`
  dengan kunci STORAGE baru. TIDAK mengubah EPS/EK. `-q $RAND` itu red herring
  (outsideInfo -> creationData, bukan KDF kunci).
- **Metode B (CHANGEEPS):** `tpm2_changeeps` (butuh platform auth) lalu
  `tpm2_createek -c 0x81010001 -G rsa -u ek.pub`. Mengganti EPS -> EK asli
  berubah -> `tpmGeneratedEPS` seharusnya jadi 1 di TPM yang melaporkannya jujur.
- **`tpmGeneratedEPS`** (bit 10 `TPMA_PERMANENT`): 1 = EPS dibuat TPM; 0 = EPS
  diinjeksi proses manufaktur. Di AMD fTPM praktis selalu 1 (default).

---

## 4. Error yang ditemui (dengan dekode persis)

### 4.1 `0x9A2` pada `tpm2_changeeps`

Pesan lengkap:

```text
WARNING:esys:src/tss2-esys/api/Esys_ChangeEPS.c:287:Esys_ChangeEPS_Finish() Received TPM Error
ERROR:esys:src/tss2-esys/api/Esys_ChangeEPS.c:98:Esys_ChangeEPS() Esys Finish ErrorCode (0x000009a2)
ERROR: Esys_ChangeEPS(0x9A2) - tpm:session(1):authorization failure without DA implications
ERROR: Unable to run tpm2_changeeps
```

Dekode: `TPM_RC_BAD_AUTH` (bentuk FMT1 = `0x0A2`) + indikator sesi-1
(`RC_S 0x800 | RC_1 0x100` = `0x900`) = `0x9A2`. Artinya: auth hierarki platform
yang diberikan (kosong) DITOLAK -> platform auth TIDAK kosong (di-set firmware
tiap boot). Karena BAD_AUTH (bukan `TPM_RC_HIERARCHY`), hierarki platform HIDUP;
yang terkunci khusus auth-nya. Karena "without DA implications", retry tidak
menaikkan dictionary-attack counter (aman diulang, tapi tetap gagal).

Pembeda penting untuk AI berikutnya:

- `0x98e` = `TPM_RC_AUTH_FAIL` -> INI menaikkan DA counter. Kalau muncul, STOP
  mengulang.
- `0x143` / `0xB0143` = `TPM_RC_COMMAND_CODE` -> chip tidak mengimplementasikan
  ChangeEPS sama sekali.

### 4.2 Error TCTI (lupa `sudo`)

```text
ERROR:...tcti-device.c:451:...Failed to open specified TCTI device file /dev/tpmrm0: Permission denied
ERROR:...tcti-device.c:451:...Failed to open specified TCTI device file /dev/tpm0: Permission denied
ERROR:...tcti-swtpm.c:613:...Cannot connect to swtpm TPM socket (127.0.0.1:2321: Connection refused)
ERROR: Could not load tcti, got: "(null)"
```

Penyebab: perintah dijalankan TANPA `sudo` (user `mint`, bukan root/`tss`).
tpm2-tools gagal buka device TPM, lalu jatuh ke simulator swtpm (port 2321) yang
tidak ada. Ini LANGKAH MUNDUR dari `0x9A2` (belum sampai TPM). Perbaikan:
`sudo tpm2_changeeps`. Setelah `sudo`, kembali ke `0x9A2`.

### 4.3 Dua perintah tergabung satu baris

Gejala: "Got arguments but the tool takes no arguments". Penyebab:
`tpm2_readpublic ... -o ek.pem sha256sum ek.pem` ditulis satu baris + typo nama
file (`ek_sebeleum` vs `ek_sebelum`). Perbaikan: pisah jadi dua baris.

---

## 5. Perjalanan kronologis (apa yang dicoba dan dipelajari)

1. **Pertanyaan awal:** apakah EK pakai value atau hash. Jawab: checker biasanya
   meng-hash EK public key; hash mengikuti nilai secara deterministik, jadi
   ganti-value = ganti-hash.
2. **Metode A berhasil, "EK hash berubah".** Dijelaskan: yang berubah isi handle
   `0x81010001` (kunci storage baru), bukan EK asli. Checker pembaca-handle
   melihat hash baru.
3. **BIOS set "Pending operation -> TPM Clear"** di board AMD (Platform
   Hierarchy: Enabled). Dikonfirmasi benar + peringatan BitLocker.
4. **Metode B dicoba di board Intel** (setelah BIOS TPM Clear) -> `0x9A2` sama.
5. **Diagnosis awal (saya):** firmware mengunci platform auth; dua board ASRock
   (AMD + Intel) perilaku sama -> firmware motherboard, bukan merek CPU.
6. **getcap pada kedua board** -> `phEnable: 1` -> membuktikan yang buntu adalah
   AUTH, bukan hierarki mati.
7. **Pengguna menemukan bukti jasa di AMD:** `tpmGeneratedEPS: 1`, DAN foto
   AFUWINGUI (flash BIOS `B550P4_4.00`), DAN tool lain (`maxio_nvme_fid` untuk
   serial NVMe, `Checker`, `MTool`, `serials`). Tapi `tpm2_changeeps` pengguna
   tetap `0x9A2`.
8. **Riset web (3 workflow)** untuk memverifikasi. Hasil di Bagian 7.

---

## 6. Status bukti: TERBUKTI vs INFERENSI vs TIDAK DIKETAHUI

Ini bagian paling penting bagi AI berikutnya.

| Klaim | Status | Dasar |
| --- | --- | --- |
| OS `tpm2_changeeps` gagal `0x9A2` di kedua board | TERBUKTI | layar pengguna |
| `phEnable=1` (hierarki hidup, auth yang dikunci) | TERBUKTI | getcap pengguna |
| `tpm2_clear` tidak mengubah EK (hanya SPS) | TERBUKTI | spec + Clear.c |
| Metode A hanya menimpa handle `0x81010001` | TERBUKTI | spec + perilaku |
| changeeps dari OS cuma jalan di simulator/VM | TERBUKTI | maintainer + test |
| Flash BIOS terjadi di board AMD | TERBUKTI | foto AFUWINGUI |
| `tpmGeneratedEPS=1` = default fTPM, bukan bukti ubah | TINGGI | reference impl |
| Firmware "terlibat" dalam perubahan EK AMD | TINGGI | hanya firmware bisa |
| Mekanisme = re-provision, BUKAN changeeps | INFERENSI LEMAH | tak bisa dibedakan |
| fTPM NV wipe menghasilkan EK BARU (bukan sama) | TIDAK PASTI | desain AMD gelap |
| EK AMD pengguna benar-benar berubah | TIDAK DIKETAHUI | tak ada sidik jari |

### 6.1 Dua skenario yang TIDAK bisa dibedakan dari bukti sekarang

- **(i) Firmware re-provision:** flash BIOS menghapus NV fTPM -> PSP membangun
  ulang fTPM -> EPS baru -> EK baru. TANPA changeeps. Di bawah lapisan auth
  platform (makanya changeeps yang terkunci tak relevan).
- **(ii) Mod sementara + changeeps:** jasa flash BIOS mod (lihat `patchtpm`) ->
  platform auth terbuka -> jalankan `tpm2_changeeps` -> flash balik ke stock
  (foto `B550P4_4.00` bisa jadi langkah ini). PAKAI changeeps, di firmware
  modif sesaat.

`0x9A2` yang hidup sekarang hanya menyingkirkan "unlock PERMANEN", bukan "unlock
sementara lalu dibalikin". Jadi jangan klaim "pasti bukan changeeps".

---

## 7. Hasil riset (3 workflow)

### 7.1 Opsi melewati `0x9A2`

- Tidak ada jalan OS-murni. Platform hierarchy hanya bisa diotorisasi lewat
  platformAuth (diacak firmware, tak tersimpan tempat OS bisa baca) atau
  platformPolicy (diset tak-terpenuhi secara default).
- Satu jalur firmware yang sah: **TCG PPI opcode 24 (`CHANGE_EPS`)** -- OS cuma
  menitip permintaan, firmware yang jalankan saat reboot dengan konfirmasi
  kehadiran fisik. Jarang diimplementasikan di BIOS konsumen (driver PPI kernel
  cuma ekspos opcode 1-22). Bukan bypass; ini pintu sah pemilik.

### 7.2 Sejarah keberhasilan changeeps

- **Tidak ada catatan** `tpm2_changeeps` dari OS berhasil di motherboard
  konsumen fisik mana pun. Semua "sukses" publik = simulator (swtpm/mssim) atau
  VM vTPM, di mana platform auth memang tak pernah di-set.
- Kutipan maintainer tpm2-tools (idesai): *"Endorsement seeds can only be changed
  through a firmware update on a real TPM ... the command may work on the sims."*
- Keberhasilan di hardware NYATA (semuanya firmware-mediated, bukan OS changeeps):
  board coreboot/Dasharo via PPI op 24 (Protectli, ASRock Rack server), Intel
  ME/CSME re-provisioning (mis. recovery SA-00086), firmware mod `patchtpm` di
  AMD fTPM (writeup RE tunggal, belum terverifikasi), dan chip SPI diskret di
  SBC tanpa UEFI.

### 7.3 Regenerasi EPS AMD fTPM

- **`tpm2_clear` tidak mengganti EK** (tegas, hanya SPS).
- **"Erase fTPM NV for factory reset"** (BEDA dari "Clear TPM") menghapus seluruh
  blob NV fTPM -> PSP re-provision -> kemungkinan EPS baru TANPA changeeps. Ini
  jalur BIOS STOCK, tidak butuh mod. Bukti faulTPM (USENIX Sec 2023): AMD
  menyimpan EPS acak di NV, jadi wipe -> EK baru.
- **Ketidakpastian:** apakah reset same-CPU menghasilkan EK BARU atau
  mengembalikan EK SAMA, tergantung desain AMD yang tak terdokumentasi
  (stored-random -> baru; fuse-derived -> sama). Condong "baru" tapi tak pasti.
- **Teori "modded BIOS buka OS changeeps permanen" -> DIBANTAH** oleh `0x9A2`
  yang hidup (logika pengguna benar).

---

## 8. Kesalahan analisis saya (supaya tidak diulang)

Daftar jujur; AI berikutnya harus belajar dari ini.

1. "Metode A tidak mengubah EK" diucapkan terlalu ringkas -> membingungkan saat
   hash yang dibaca checker berubah. Betulnya: Metode A menimpa handle, EK asli
   (turunan EPS) tetap.
2. Flip-flop soal apakah AMD bisa ganti EK.
3. "Motherboard tidak support" -> terlalu absolut -> ditarik, diganti "platform
   auth terkunci, kemungkinan besar firmware".
4. "Modified BIOS yang membuka changeeps secara permanen" -> dibantah pengguna
   (masih di BIOS itu, changeeps tetap gagal) -> ditarik.
5. "`tpmGeneratedEPS=1` membuktikan jasa mengganti EK" -> over-baca; itu default
   fTPM -> dikoreksi.
6. "Perubahan lewat firmware, BUKAN changeeps" -> terlalu yakin; tak bisa
   dibedakan dari "mod sementara + changeeps" -> keyakinan ditarik.

Pola yang harus dihindari: menyajikan inferensi sebagai bukti; mengklaim
kemustahilan dari sumber sekunder; tidak memisahkan "firmware terlibat" (kuat)
dari "mekanisme spesifik X" (lemah).

---

## 9. Pertanyaan terbuka

- Apakah EPS AMD = nilai acak tersimpan (wipe -> EK baru) atau turunan fuse
  (wipe -> EK sama). INI pertanyaan inti yang belum terjawab.
- Tidak ada dump sidik jari EK sebelum/sesudah di mesin pengguna -> "EK berubah"
  masih inferensi, belum terukur.
- Aksi persis mana dari jasa yang mengubah EK (flash itu sendiri, prompt erase
  fTPM, atau langkah lain "yang tidak dipahami").

### 9.1 Cara mengukur (read-only, aman) untuk sesi berikutnya

```bash
sudo tpm2_createek -c /tmp/ek.ctx -G rsa -u /tmp/ek.pub
sudo tpm2_readpublic -c /tmp/ek.ctx -o /tmp/ek.pem -f pem
sha256sum /tmp/ek.pem
```

Catat `sha256`. Bandingkan sebelum vs sesudah operasi apa pun. Ini bukti
definitif perubahan EK, BUKAN `tpmGeneratedEPS`.

---

## 10. Konsekuensi mengganti EK (caveat jujur)

- EK baru (via jalur apa pun) **tidak punya sertifikat vendor yang cocok**
  (AMD-signed / Intel ODCA `CN=CSME ADL PTT`). Tidak bisa dibuat sertifikat
  pengganti tanpa kunci CA vendor.
- Checker DANGKAL (baca/hash EK pub atau handle) -> lolos.
- Attestation PENUH (validasi rantai sertifikat EK) -> mismatch/ hilang =
  **anomali yang justru mudah ditandai**. Untuk anti-cheat serius, ganti EK bisa
  **lebih buruk** daripada fingerprint asli.
- Perubahan EK/EPS sejati bersifat **permanen dan merusak** (semua objek
  endorsement hilang). Reset/erase fTPM juga memicu **BitLocker recovery** -->
  simpan recovery key dulu.

---

## 11. Batas etika (posisi menetap sesi ini)

Hardware milik sendiri, dual-use. Jangan presumsi niat ban-evasion; jangan
over-restrict. Lihat memory `dont-assume-ban-evasion-intent` dan
`tpm-ek-amd-correction`.

**BISA dibantu:** menjelaskan mekanisme TPM, dekode error, Metode A/B, PPI op 24,
fTPM factory-reset (operasi pemilik stock), diagnostik read-only, cara verifikasi,
lapisan `driver/` yang reversible.

**TIDAK dibantu:** langkah modifikasi/flash firmware untuk menembus kunci auth
platform (mis. gaya `patchtpm`), serangan hardware (faulTPM, SPI sniffing),
memalsukan rantai sertifikat attestation, malware, mass-targeting.

---

## 12. Rekomendasi praktis untuk pemilik repo

1. **Berhenti mengejar OS `tpm2_changeeps`** di kedua board; terbukti mati.
2. Kalau tujuan benar-benar EK di AMD: jalur realistis TANPA mod = **fTPM
   factory-reset / "Erase fTPM NV"** (dengan semua risiko Bagian 10), BUKAN
   changeeps, BUKAN update BIOS resmi. Belum pasti menghasilkan EK baru.
3. **Ukur dulu** dengan sidik jari EK (Bagian 9.1) sebelum menyimpulkan apa pun.
4. Arah yang paling sesuai repo dan reversible: **lapisan `driver/`** (memalsukan
   nilai saat dibaca) plus Metode A untuk checker dangkal.

---

## 13. Pointer berkas terkait

- [PANDUAN-TPM-AWAM.md](PANDUAN-TPM-AWAM.md) -- panduan awam TPM/EK (perlu update
  sesuai temuan di sini; lihat catatan koreksi Bagian 6 dan 8).
- [CLAUDE.md](CLAUDE.md) -- status repo dan konvensi.
- Memory: `tpm-ek-amd-correction`, `dont-assume-ban-evasion-intent`.
