# Panduan Awam — Mengganti EK TPM dan Apa Saja Syaratnya

Lanjutan dari [PANDUAN-AWAM.md](PANDUAN-AWAM.md), khusus membahas **chip TPM**
dan satu pertanyaan utama: **"nomor mesin" permanen TPM (namanya EK) itu apakah
bisa diganti, dan kalau bisa, syaratnya apa saja?** Ditulis untuk orang awam,
tidak perlu latar belakang teknis.

---

> **Intisari (baca ini dulu).** Mengganti EK (si "nomor rangka" TPM) itu
> **bisa** — termasuk di **AMD** — lewat perintah `tpm2_changeeps` +
> `tpm2_createek` di tpm2-tools, **bukan** lewat metode "clear" yang beredar
> (clear cuma mengganti gembok). Tapi bedakan dua hal: mengganti **nomor**-nya
> (yang dibaca kebanyakan pemeriksa) itu bisa di hampir semua chip dengan setup
> yang benar; sedangkan membuat **"akta" bertanda tangan pabrik asli** untuk
> nomor baru itu yang sulit (AMD tidak bisa; Intel gen 11+ bisa lokal tapi tetap
> terlacak). Dan sebelum apa pun: **amankan recovery key BitLocker.**

---

## 1. TPM itu apa, sih?

TPM (Trusted Platform Module) adalah **chip brankas kecil** di motherboard.
Tugasnya menyimpan kunci-kunci rahasia dan satu **identitas hardware** yang
sulit dipalsukan. Windows 11 mewajibkannya, dan BitLocker memakainya untuk
mengunci hardisk.

TPM bisa berupa chip terpisah, tapi di kebanyakan PC modern ia "menumpang" di
dalam CPU sebagai **firmware**: di Intel namanya **PTT**, di AMD namanya
**fTPM**. Perbedaan "menumpang di CPU" inilah yang nanti bikin Intel dan AMD
sedikit berbeda, terutama soal "akta".

---

## 2. Kenalan dengan "nomor-nomor" di dalam TPM

Di dalam brankas TPM ada beberapa hal yang **berbeda**. Jangan disamakan,
karena di sinilah banyak orang salah paham:

- **EK (Endorsement Key) = "nomor rangka".** Bayangkan nomor rangka mobil (VIN),
  lengkap dengan **"akta lahir"** (namanya *sertifikat EK*) yang ditandatangani
  pembuatnya, yaitu Intel atau AMD. Inilah identitas yang mau kamu ganti.
- **SRK dan kunci-kunci storage = "gembok yang bisa diganti."** Ini kunci kerja
  biasa di dalam brankas. Mengganti yang ini gampang.
- **"Laci nomor `0x81010001`" = tempat yang biasa diintip program.** Sebagian
  program membaca isi "laci" ini untuk ambil identitas.

Penting dipahami: **"nomor" EK dan "akta" EK itu dua hal terpisah.** Nomor bisa
dicetak ulang; akta yang sah hanya bisa dari pabrik. Pembedaan ini yang
menentukan apakah usahamu "berhasil" atau tidak.

---

## 3. Dua metode yang sering tertukar (sumber kebingungan)

Ini akar semua kebingungan: ada **dua metode berbeda** yang sering dikira sama.

| Metode | Urutan perintah inti | Benih TPM yang diaduk | Mengubah EK? |
| --- | --- | --- | --- |
| **A. CLEAR** (beredar di komunitas) | `tpm2_clear` lalu `tpm2_createprimary -C o` lalu `tpm2_evictcontrol -C o` | Benih **storage** | **Tidak** |
| **B. CHANGEEPS** | `tpm2_changeeps` lalu `tpm2_createek` | Benih **endorsement** | **Ya** |

Keduanya sama-sama "boot Linux lalu jalankan perintah `tpm2`", makanya gampang
tertukar — padahal **isi perintah dan hasilnya beda.** Di bawah ini **kedua metode dibahas
lengkap dengan urutan perintahnya**, berikut bukti kenapa hasilnya berbeda.
Syarat lengkap Metode B ada di Bagian 4.

### Metode A dulu, atau langsung B? (pertanyaan paling sering)

Jawaban singkat: **langsung Metode B. Metode A bukan pemanasan wajib.** Keduanya
resep terpisah untuk tujuan berbeda, bukan langkah 1 dan langkah 2.

Biar tidak bingung, pisahkan **tiga hal** yang sering dikira satu paket:

1. **Persiapan (dipakai kedua metode).** Amankan recovery key BitLocker (Bagian
   6), lalu boot **langsung ke live USB Linux** supaya "izin platform" masih
   terbuka (Windows belum sempat merebut TPM lagi). Inilah yang sebenarnya
   dibutuhkan Metode B — bukan Metode A.
2. **Metode A (CLEAR).** Resep yang berdiri sendiri; cuma menaruh kunci lain di
   laci `0x81010001`. **EK tidak berubah.** Lewati metode ini kalau tujuanmu EK.
3. **Metode B (CHANGEEPS).** Resep yang benar-benar mengganti EK. Yang ia butuh
   hanya **izin platform** (dari persiapan poin 1), **bukan** `tpm2_clear` dulu.

**Kenapa jangan A dulu baru B?** Karena malah bentrok. Laci `0x81010001` itu
**rumah tempat EK biasa duduk.** Metode A sudah menaruh kunci lain di laci itu;
lalu Metode B ingin menaruh EK baru di laci yang sama → **gagal**, kecuali laci
itu dikosongkan dulu. Jadi menjalankan A dulu bukan cuma sia-sia, tapi bikin
repot.

Jadi, **urutan yang benar kalau mau ganti EK** (cukup Metode B):

1. Amankan recovery key BitLocker (Bagian 6).
2. Boot **langsung** ke live USB Linux (jangan masuk Windows dulu).
3. `tpm2_changeeps` → benih endorsement baru → **EK lama berganti.**
4. `tpm2_createek` → wujudkan EK baru (boleh ditaruh di `0x81010001`).
5. (Opsional) urusan "akta"/sertifikat — lihat Bagian 4.

> **Penting — "izin platform" tergantung firmware motherboard-mu.** Izin ini
> **tidak selalu** terbuka. Sebagian firmware (BIOS/UEFI) membiarkannya **kosong**
> saat boot — seperti di mesin AMD yang berhasil tadi — sehingga `tpm2_changeeps`
> bisa jalan. Tapi banyak firmware UEFI justru **mengacak atau mengunci** izin
> platform sebelum OS menyala; di board seperti itu `tpm2_changeeps` akan
> **gagal** walau kamu sudah boot live Linux, dan itu **bukan salahmu** — memang
> begitu perilaku firmware-nya. Inilah salah satu alasan ganti EK sering jadi
> **jasa spesialis per-motherboard**: mereka tahu board mana yang izin
> platform-nya kosong.

Ringkasnya: **tidak ada "A lalu B" — pilih salah satu.** Mau sekadar ganti isi
laci, pakai A; mau ganti EK sungguhan, langsung B.

Urutan **lengkap dari awal** (persiapan Windows → BIOS → Debian → selesai) untuk
kedua metode ada di **Bagian 10**.

### Kenapa hasilnya beda: ada beberapa "benih" di dalam TPM

Kunci memahaminya: di dalam TPM bukan hanya ada satu "benih induk", melainkan
**beberapa benih yang terpisah**, dan masing-masing menurunkan kelompok kunci
yang berbeda. Dua yang penting di sini:

- **Benih storage** → menurunkan gembok/kunci kerja biasa (SRK, isi laci).
- **Benih endorsement** → menurunkan **EK** (si "nomor rangka").

Dari sini semuanya jadi jelas:

- `tpm2_clear` hanya **mengaduk ulang benih storage**. Benih endorsement **tidak
  disentuh**, sehingga **EK tetap sama.**
- `tpm2_changeeps` justru **mengaduk ulang benih endorsement**. Karena EK
  diturunkan dari benih itu, **EK ikut berganti.**

Jadi dua kalimat yang tadinya terdengar bertentangan — "clear tidak mengubah EK"
(Metode A) dan "EK bisa diganti" (Metode B, Bagian 4) — sebenarnya **tidak
bertentangan sama sekali.** Keduanya benar, karena **menyentuh benih yang berbeda
lewat perintah yang berbeda.** Bukan faktanya yang berubah-ubah, melainkan memang
dua operasi yang berlainan.

> **Jebakan yang sering bikin salah paham.** `tpm2_clear` **menghapus salinan EK
> yang menempel di laci `0x81010001`.** Jadi sesaat setelah clear, program yang
> naif membaca laci itu bisa **mengira "EK hilang/berubah"** — padahal kalau EK
> dicetak ulang (`tpm2_createek`), ia muncul **sama persis**, sebab benih
> endorsement-nya tidak pernah diubah. Inilah sumber mitos "clear mengganti EK".

Bukti ringkasnya, langsung dari kode dan dokumentasi resmi:

- **Kode referensi TPM 2.0 (`Clear.c`):** saat `TPM2_Clear` berjalan, satu-satunya
  benih yang diacak ulang adalah benih **storage**
  (`CryptGenerateRandom(PRIMARY_SEED_SIZE, gp.SPSeed.t.buffer)`); menyisir seluruh
  fungsi itu, **tidak ada** satu baris pun yang mengacak ulang benih endorsement.
  Clear juga mengosongkan 3 kunci auth (owner/endorsement/lockout) dan menyegarkan
  nilai *proof* — tapi proof bukan benih, jadi EK tetap.
- **man `tpm2_changeeps` (tpm2-tools):** *"Replaces the active endorsement primary
  seed with a new one generated off the TPM2 RNG ... This command requires platform
  auth."* Perintah inilah — bukan `clear` — yang mengganti benih endorsement (di
  dalam kodenya memanggil `Esys_ChangeEPS` pada hierarki platform).
- **man `tpm2_createek`:** EK adalah *"the primary object of the endorsement
  hierarchy"* — yaitu diturunkan dari benih endorsement, maka mengganti benih itu
  sama dengan mengganti EK. (Sebaliknya, `tpm2_createprimary -C o` di Metode A
  membuat kunci di hierarki *owner/storage*, bukan endorsement — jadi tak mungkin
  menyentuh EK.)
- **Catatan jujur soal istilah:** nama "benih storage/endorsement" (istilah
  teknisnya SPS/EPS) berasal dari **spesifikasi TPM 2.0**, bukan tulisan di dalam
  repo tpm2-tools. Yang dibuktikan langsung oleh repo tpm2-tools adalah bahwa
  `clear` dan `changeeps` dua perintah **berbeda** yang menyentuh keadaan TPM yang
  berbeda.

### Metode A (CLEAR) langkah demi langkah — kenapa EK tetap

Metode yang banyak beredar (boot Linux dari USB lalu jalankan `tpm2_clear` dan
beberapa perintah) sebenarnya hanya main di level gembok:

1. `tpm2_clear` → **mengosongkan brankas dan mengganti gembok.** Nomor rangka
   (EK) **tidak tersentuh.**
2. `tpm2_createprimary ...` → membuat gembok baru.
3. `tpm2_evictcontrol ... 0x81010001` → menempel gembok itu di "laci".

Hasilnya: isi laci berubah, tapi EK tetap. Jadi metode ini hanya "berhasil"
kalau program pemeriksa kebetulan membaca laci itu, dan **gagal** kalau yang
diperiksa EK. Kalau tujuanmu sungguh-sungguh mengganti EK, metode clear **bukan
yang kamu cari** — lihat Bagian 4.

### Kenapa harus "TPM Clear" di BIOS dulu, dan untuk apa tiap langkah

Banyak yang bingung kenapa harus menyetel "Pending Operation -> TPM Clear" di
BIOS lebih dulu. Ini sebabnya, plus tujuan tiap langkah:

- **Kenapa lewat BIOS, tidak cukup `tpm2_clear` di Linux?** Windows memasang
  "kunci pengaman" rahasia (disebut *lockout auth*) di TPM saat mengelolanya.
  Dari Linux, `tpm2_clear` secara default meminta kunci itu, jadi bisa **gagal**
  kalau kuncinya tak diketahui atau TPM sedang "terkunci karena terlalu banyak
  salah coba". Opsi **"TPM Clear" di BIOS** memakai jalur **kehadiran fisik**
  (wewenang firmware): ia mereset TPM **tanpa perlu tahu kunci Windows** dan
  mengosongkan semua kunci auth. Hasilnya TPM jadi **bersih dan tanpa pemilik**,
  sehingga perintah berikutnya bisa jalan tanpa dihadang izin.
- **Kenapa harus boot langsung ke Linux, bukan Windows dulu?** Kalau Windows
  menyala duluan, ia langsung **mengambil alih TPM lagi**: memasang kunci
  pengaman baru dan mengunci ulang BitLocker. Itu memasang kembali penghalang
  dan mengubah keadaan sebelum kamu sempat bekerja. Jadi TPM harus "ditangkap"
  selagi masih kosong.
- **Untuk apa tiap perintah:**
  - `tpm2_clear` → mereset benih storage dan memastikan kunci auth kosong dari
    sisi Linux (mengulang kerja BIOS, sebagai pengaman).
  - `openssl rand ...` + `-q` → *niatnya* mengacak key baru, tapi ini **mubazir**
    (lihat kotak di bawah).
  - `tpm2_createprimary -C o ...` → membuat "gembok" (key) baru di brankas.
  - `tpm2_readpublic ...` → menyimpan bagian publik key itu ke file, untuk kamu
    lihat atau lampirkan.
  - `tpm2_evictcontrol ... 0x81010001` → menempel key itu permanen di "laci"
    yang biasa diintip program. Inilah satu-satunya nilai yang benar-benar
    berubah dan terbaca.

### Metode B (CHANGEEPS) langkah demi langkah — ini yang benar-benar ganti EK

Kalau tujuanmu sungguh mengganti EK, inilah urutannya. Perintah intinya hanya
dua, tapi **prasyaratnya ketat** (rincian lengkap di Bagian 4):

1. **(Prasyarat) Amankan dulu recovery key BitLocker** (Bagian 6) — kalau
   dilewati, hardisk bisa terkunci.
2. **(Prasyarat) Buka "izin platform".** `tpm2_changeeps` butuh *platform auth*,
   yang **biasanya** terbuka dari **live USB Linux** dengan TPM bersih — tapi
   **tergantung firmware** (lihat kotak "izin platform tergantung firmware" di
   subbagian "Metode A dulu, atau langsung B?"; daftar OS di Lampiran B).
3. `tpm2_changeeps` → membuat **benih endorsement baru** dari RNG TPM. Sejak
   langkah ini **EK lama benar-benar berganti**; objek endorsement lama hilang.
4. `tpm2_createek -c ek.ctx ...` → mewujudkan EK baru (turunan benih baru), bila
   perlu ditaruh di handle standar `0x81010001`.
5. **(Opsional, sesuai pemeriksa)** urusan "akta"/sertifikat — lihat Bagian 4.
   Ingat: akta baru **tidak** bertanda tangan pabrik asli, jadi pemeriksa yang
   benar-benar teliti tetap bisa mendeteksinya.

Hasil akhirnya **permanen**: EK berubah sungguhan dan EK lama umumnya tak bisa
dikembalikan. Timbang dulu konsekuensinya (Bagian 4 dan 6) sebelum menjalankan.

> **Hasil verifikasi terhadap repo tpm2-tools (Metode A).** Semua perintah CLEAR itu **valid dan
> jalan** (asalkan, berkat BIOS clear tadi, kunci auth sudah kosong dan laci
> `0x81010001` belum terisi). Tapi dua catatan penting: (1) `-q` itu opsi
> *outside-info*, **bukan** *unique-data* (yang benar `-u`), dan man page-nya
> sendiri bilang ia *"does not contribute in creating statistically unique
> object"* — jadi `openssl rand` di situ **tidak mengacak key sama sekali**;
> yang membuat nilainya berubah adalah reseed dari `clear`, bukan angka acakmu.
> Artinya **tidak ada yang perlu "dibetulkan"** di perintah itu untuk tujuannya.
> (2) **Tidak satu pun** perintah ini menyentuh EK. Jadi repo-nya "bekerja
> dengan baik" secara mekanis, tapi metodenya **tidak** mengganti nomor rangka
> (EK) seperti yang diklaim.

---

## 4. Kalau tujuanmu mengganti EK, ini semua syaratnya

Mengganti EK (Metode B) memang bisa, tapi **bukan satu klik**. Anggap ini
checklist:

1. **Syarat 1 — Perintah yang benar: `tpm2_changeeps` lalu `tpm2_createek`.**
   `tpm2_changeeps` membuat *benih endorsement* (EPS) baru secara acak; karena
   EK diturunkan dari benih itu, **nomor EK ikut baru**. Lalu `tpm2_createek`
   mencetak ulang EK baru di handle standar (`0x81010001`). Perintah `clear`
   tidak melakukan ini.
2. **Syarat 2 — "Izin platform" harus terbuka.** `tpm2_changeeps` menuntut izin
   level tertinggi (*platform auth*). Izin ini paling mudah terbuka dari
   lingkungan bersih seperti **live USB Linux** (saat izinnya masih
   kosong/default). Dari Windows yang sudah berjalan biasanya **tidak bisa**.
   **Catatan jujur:** terbuka-tidaknya izin ini **tergantung firmware** — banyak
   UEFI/BIOS mengacak atau mengunci izin platform sebelum OS menyala, sehingga di
   sebagian board `tpm2_changeeps` tetap **gagal** walau sudah boot Linux (itu
   perilaku firmware, bukan kesalahanmu).
   Inilah alasan jasa/metode yang sukses selalu **booting ke Linux khusus**
   lebih dulu. (OS apa saja yang bisa menjalankan `tpm2`: lihat Lampiran B.)
3. **Syarat 3 — Urusan "akta" (sertifikat), sesuai target pemeriksa.** EK baru
   itu nomor tanpa surat. Ada dua tingkat:
   - **Kebanyakan pemeriksa HWID** cuma membaca **nomor EK / hash-nya**, tidak
     mengecek tanda tangan pabrik sampai ke akar. Untuk mereka, ganti nomor saja
     **sudah cukup** — dan agar konsisten, "akta" bisa ditulis ke tempat
     penyimpanannya (indeks NV `0x01C00002`) pakai `tpm2_nvwrite`.
   - **Pemeriksa ketat (attestation penuh)** memverifikasi akta sampai akar
     pabrik. Di sinilah merek menentukan (lihat Bagian 5).
4. **Syarat 4 — Hardware mengizinkan, dan benih baru menetap.** Di fTPM (nebeng
   CPU), benih baru dari `changeeps` umumnya **tersimpan di penyimpanan fTPM dan
   menetap** setelah reboot. (Catatan jujur: apakah ia menetap itu perilaku
   *firmware*, dan tidak bisa dibuktikan dari source tpm2-tools — tapi pada
   kasus AMD nyata terbukti menetap.) Sebagian motherboard/firmware bisa rewel
   (gagal atau perlu langkah ekstra), itu sebabnya ini sering jadi **jasa
   spesialis**, bukan tutorial satu klik. Chip TPM fisik terpisah biasanya
   paling mudah.
5. **Syarat 5 — Siap dengan konsekuensinya (tidak bisa di-undo).** Objek di
   "brankas endorsement" lama hilang; kalau TPM juga di-clear dan ada BitLocker,
   kamu butuh recovery key 48 digit (Bagian 6); dan EK lama umumnya **tidak bisa
   dikembalikan.**

> **Kenyataan pahit (untuk pemeriksa ketat).** Kalaupun kamu bikin akta baru, di
> Intel gen 11+ akta itu ditandatangani "notaris dalam chip" yang **unik untuk
> chip-mu**, jadi masih bisa dilacak balik ke komputer yang sama. **Ganti EK
> bukan berarti jadi anonim** di mata sistem yang benar-benar teliti.

---

## 5. Ringkasan menurut jenis chip

Pisahkan dua pertanyaan berbeda — ini kunci yang sering tertukar:

| Jenis chip | Ganti **nomor** EK (yang dibaca kebanyakan pemeriksa)? | Bikin **akta** bertanda tangan pabrik asli? |
| --- | --- | --- |
| AMD (fTPM) | **Bisa**, dengan setup Linux yang benar | Tidak (butuh kunci rahasia AMD) |
| Intel gen 11 ke atas | Bisa | Semi: "notaris dalam chip" (ODCA), tapi tetap terlacak |
| Intel di bawah gen 11 | Bisa, tapi rapuh | Rapuh (perlu server online Intel yang sering gagal) |
| Chip TPM fisik terpisah | Bisa | Tergantung pembuat chip |

Jadi koreksi penting: **AMD BISA ganti nomor EK** (kolom tengah) — itulah yang
dilakukan jasa/metode Linux yang sukses. Yang AMD **tidak** bisa cuma kolom
kanan: membuat akta yang benar-benar ditandatangani pabrik AMD. Dan karena
kebanyakan sistem HWID hanya membaca kolom tengah, mengganti nomor saja sudah
berpengaruh.

---

## 6. Bahaya yang wajib kamu tahu lebih dulu

> **Awas, BitLocker!** Kalau hardisk-mu dienkripsi BitLocker atau Device
> Encryption (ini **default** di banyak Windows 11), menyentuh/meng-clear TPM
> membuat **kunci pembuka hardisk hilang.** Windows akan meminta **recovery key
> 48 digit**; kalau kamu tidak memilikinya, datamu bisa **terkunci selamanya.**
> Cek dulu lewat Command Prompt (admin): ketik `manage-bde -status`, lalu simpan
> recovery key-mu di tempat aman sebelum menyentuh TPM.

Bahaya lain yang sering dilupakan:

- **PIN Windows Hello dan kredensial tersimpan ikut hilang** — harus diatur
  ulang.
- **Operasi EK/EPS itu level platform** dan **tidak bisa di-"undo".** EK lama
  tidak bisa dikembalikan.
- **Hasil bisa bervariasi antar motherboard/firmware** — ada yang mulus, ada
  yang gagal atau butuh langkah khusus. Inilah kenapa sering diserahkan ke jasa
  yang sudah tahu persis board-mu.

---

## 7. Hubungannya dengan HWID Spoofer ini

Ada dua cara berpikir yang **berbeda**:

- **Mengganti EK secara fisik (lewat `tpm2_changeeps` + `tpm2_createek`).**
  Benar-benar mengubah isi TPM, menetap setelah reboot, dan **bisa di AMD maupun
  Intel** dengan setup Linux yang tepat. Kekurangannya: berisiko (BitLocker),
  butuh izin platform (boot Linux khusus), hasil tergantung board, dan untuk
  pemeriksa super-ketat tetap bisa terlacak.
- **Cara alat ini (lapisan `driver/`).** Memasang semacam **"juru bicara"** di
  Windows yang menjawab dengan nomor palsu saat ada program bertanya, tanpa
  mengubah chip aslinya. Kelebihannya: bisa dikembalikan, konsisten (dari satu
  "benih"), dan tidak merusak BitLocker. Kekurangannya: hanya aktif selama juru
  bicara jalan, dan harus ikut memalsukan "akta" yang dibaca, bukan cuma nomor.

Keduanya sah sebagai pendekatan; pilih sesuai kebutuhan. Mengganti EK fisik itu
**permanen dan nyata**; pendekatan driver itu **sementara dan reversibel.**

---

## 8. Ringkasan satu paragraf

EK adalah "nomor rangka" TPM beserta aktanya dari pabrik. Menggantinya **bisa**
— pakai `tpm2_changeeps` lalu `tpm2_createek`, bukan metode clear yang cuma
mengganti gembok — dan ini **berlaku di AMD juga**, bukan cuma Intel. Syaratnya:
perintah yang benar, izin platform terbuka (umumnya dari live USB Linux),
hardware yang mengizinkan, dan kesiapan menerima perubahan permanen. Yang
membedakan merek bukanlah "bisa/tidak ganti nomor", melainkan "bisa/tidak bikin
akta bertanda tangan pabrik asli": AMD tidak bisa, Intel gen 11+ bisa lokal tapi
tetap terlacak. Karena kebanyakan sistem HWID hanya membaca nomornya, mengganti
nomor saja sudah berpengaruh. Apa pun pilihanmu: **amankan recovery key
BitLocker dulu.**

---

## 9. Catatan penting

- Pakai pengetahuan ini hanya pada komputer **milikmu sendiri** dan untuk
  keperluan yang **sah** (riset keamanan, menguji sistemmu, privasi pribadi).
  Memakainya untuk mengakali ban di layanan orang lain bisa melanggar aturan
  layanan tersebut.
- **Backup dulu**, terutama recovery key BitLocker, sebelum menyentuh TPM.
- `tpm2_changeeps`, `tpm2_createek`, dan `tpm2_clear` adalah operasi berisiko
  dan **tidak bisa dibatalkan.** Kalau ragu, jangan lakukan di mesin utama.
- Penjelasan non-TPM lainnya ada di [PANDUAN-AWAM.md](PANDUAN-AWAM.md); gambaran
  teknis keseluruhan ada di [README.md](README.md).

---

## 10. Runtutan lengkap di Debian 13 / Linux Mint (langkah demi langkah)

Bagian ini menyatukan semuanya jadi **satu urutan jelas**, dari menyalakan PC
sampai selesai. **Baca seluruhnya dulu** sebelum mulai, lalu pilih **salah satu**
metode (A atau B), jangan dua-duanya.

> **WAJIB BACA — ini penyebab PC "terkunci"/brick, bukan perintah tpm2-nya.**
> Penyebab brick paling umum adalah **BitLocker**. Begitu TPM di-clear/diubah,
> kunci BitLocker lama hangus; Windows akan minta **recovery key 48 digit**.
> Tanpa key itu, data di hardisk bisa **terkunci selamanya.** Maka Langkah 0 di
> bawah (amankan recovery key) itu **wajib**, bukan opsional. Idealnya pakai
> **PC/SSD percobaan**, bukan mesin utama.

**Debian atau Linux Mint — perintahnya sama.** Kalau kamu pakai **Linux Mint**,
ikuti langkah di bawah **sama persis**: Mint berbasis Ubuntu/Debian, memakai `apt`
yang sama, dan tpm2-tools-nya identik. Yang berbeda hanya **nama entri di menu
boot** (**"Start Linux Mint"**, bukan "Debian GNU/Linux Live") — sudah ditandai di
tiap langkah. Malah `apt install` di Mint biasanya **lebih mulus** karena otomatis
terhubung ke repo internet.

### Langkah 0 — Siapkan dulu (di Windows, SEBELUM menyentuh TPM)

1. Buka **Command Prompt sebagai admin**, cek enkripsi:

   ```
   manage-bde -status
   ```

   Kalau ada drive dengan "Protection On" / "Percentage Encrypted: 100%", berarti
   BitLocker/Device Encryption aktif.
2. **Ambil dan simpan recovery key** (simpan di HP atau flashdisk lain — JANGAN
   cuma di PC ini):
   - Cara termudah: buka `https://account.microsoft.com/devices/recoverykey`
     (login akun Microsoft yang sama dengan PC), atau
   - Lewat perintah: `manage-bde -protectors -get C:` lalu catat "Recovery
     Password" yang 48 digit.
3. **Suspend BitLocker** supaya nanti tidak langsung minta key:

   ```
   manage-bde -protectors -disable C: -RebootCount 0
   ```

   (`-RebootCount 0` = tetap ter-suspend sampai kamu nyalakan lagi, walau reboot
   berkali-kali.)
4. Buat **USB Debian versi LIVE** — **bukan** installer (ini penting, lihat kotak
   di bawah). Tulis ISO-nya ke flashdisk pakai Rufus atau Etcher (skema **GPT**),
   dan **verifikasi checksum-nya** dulu. tpm2-tools-nya dipasang nanti di Langkah 2
   — masuk ke RAM, **tidak menyentuh hardisk**.

Link download resmi (dicek 2026-12-12):

- **Debian Live (amd64)** — folder yang selalu berisi versi terbaru:
  `https://cdimage.debian.org/debian-cd/current-live/amd64/iso-hybrid/` — pilih
  satu edisi, misalnya `debian-live-13.8.0-amd64-xfce.iso` (ringan, ~3,6 GB) atau
  `debian-live-13.8.0-amd64-gnome.iso`. Checksum ada di file `SHA256SUMS` dalam
  folder yang sama; cara verifikasinya: `https://www.debian.org/CD/verify`.
- **Linux Mint (paling gampang untuk pemula)** —
  `https://linuxmint.com/download.php` (versi stabil terbaru Mint 22.3; pilih
  edisi **Cinnamon**). USB-nya otomatis boot ke desktop Live. Verifikasi lewat
  file `sha256sum.txt` di halaman unduhannya.

> **JANGAN pakai image "installer" — itu yang bisa menghapus Windows.** Kamu
> **tidak perlu meng-install** Debian; cukup **menjalankannya dari USB (mode
> Live)**, dan mode Live **tidak menyentuh hardisk sama sekali** sehingga Windows
> aman. Kalau saat booting USB menunya hanya menampilkan *"Install" / "Graphical
> install" / "Advanced options" / "Install with speech synthesis"* (tanpa pilihan
> *Live*), berarti itu **image installer yang salah** → **matikan saja PC** (belum
> ada yang berubah di hardisk), unduh image **Live** di atas, lalu ulangi.
> Alternatif paling gampang untuk pemula: **Linux Mint** — USB-nya otomatis boot ke
> desktop Live ("Try") tanpa meng-install.

### Langkah 1 — Clear TPM lewat BIOS, lalu boot ke Debian

1. Restart → masuk **BIOS/UEFI** (biasanya tekan Del atau F2 saat booting).
2. Cari menu **Trusted Computing** / **Security** → set
   **"Pending Operation" = "TPM Clear"** (kadang namanya "Clear TPM"). Ini mereset
   TPM lewat jalur firmware dan mengosongkan semua kunci auth.
3. Set **USB sebagai urutan boot pertama**, lalu Save & Exit.
4. Boot dari USB. Di menunya, pilih entri **"Debian GNU/Linux Live"** — yang masuk
   ke desktop **tanpa meng-install**; **jangan** pilih "Install" atau "Graphical
   install". (Di Linux Mint: pilih **"Start Linux Mint"**.)
5. **PENTING: boot LANGSUNG ke USB/Linux, jangan ke Windows.** Kalau Windows
   menyala duluan, ia merebut TPM lagi (pasang kunci baru + re-seal BitLocker) dan
   kamu harus mengulang dari Langkah 1.

### Langkah 2 — Di Debian: login, jadi root, pasang tpm2-tools

Setelah masuk Debian, buka Terminal dan ketik berurutan:

```
sudo su
apt update
apt install -y tpm2-tools openssl
ls -l /dev/tpm*
```

- `sudo su` → jadi root (semua perintah `tpm2_*` butuh hak root).
- `apt update` lalu `apt install ...` → memasang alatnya (**butuh koneksi
  internet**; kalau di Debian Live paketnya tak ketemu, **Linux Mint** paling
  mulus karena apt-nya langsung ke repo internet).
- `ls -l /dev/tpm*` → **harus** muncul `/dev/tpm0` dan/atau `/dev/tpmrm0`. Kalau
  kosong/error, TPM mati di BIOS → nyalakan dulu (PTT/fTPM).

Sampai sini **sama untuk Metode A maupun B.** Tapi sebelum mengubah apa pun,
**rekam dulu kondisi EK sekarang** (Langkah 2b) agar nanti bisa dibandingkan.

### Langkah 2b — Backup dan catat nilai EK (SEBELUM diubah)

Langkah ini **read-only** (cuma membaca), jadi aman dan tidak mengubah apa pun.
Tujuannya: punya "sidik jari" EK sekarang untuk dibandingkan setelah selesai.
(Ingat: BIOS clear di Langkah 1 **tidak** mengubah EK, jadi yang kamu rekam di
sini masih EK asli.)

```
sudo tpm2_getcap properties-fixed > tpm_info_sebelum.txt
sudo tpm2_getcap handles-persistent > handles_sebelum.txt
sudo tpm2_createek -c ek_sebelum.ctx -G rsa
sudo tpm2_readpublic -c ek_sebelum.ctx -f pem -o ek_sebelum.pem
sha256sum ek_sebelum.pem
```

Baris per baris:

- `tpm2_getcap properties-fixed` → info tetap TPM (merek, versi firmware),
  disimpan ke file sebagai patokan.
- `tpm2_getcap handles-persistent` → daftar "laci" yang terisi (lihat apakah
  `0x81010001` sudah ada isinya).
- `tpm2_createek -c ek_sebelum.ctx -G rsa` → **membentuk EK yang berlaku sekarang**
  ke file sementara (`ek_sebelum.ctx`), **tanpa** menempelkannya ke laci
  `0x81010001` — jadi tidak mengubah keadaan.
- `tpm2_readpublic ... -o ek_sebelum.pem` → menyimpan kunci publik EK itu dalam
  bentuk teks (PEM).
- `sha256sum ek_sebelum.pem` → mencetak **"sidik jari" EK** (satu baris hex).
  **Catat/foto angka ini**, dan salin semua file `*_sebelum.*` ke flashdisk lain.

Setelah backup aman, barulah pilih **SATU** metode:

### Langkah 3A — Metode A (CLEAR): cuma ganti isi laci, EK tetap

```
tpm2_clear
tpm2_createprimary -C o -g sha256 -G rsa -c primary.ctx
tpm2_evictcontrol -C o -c primary.ctx 0x81010001
```

Baris per baris:

- `tpm2_clear` → reset TPM dari sisi Linux (mengulang kerja BIOS; aman karena
  kunci auth sudah kosong). Mengaduk **benih storage** saja.
- `tpm2_createprimary -C o -g sha256 -G rsa -c primary.ctx` → bikin "gembok"
  (kunci storage) baru. `-C o` = hierarki owner/storage; `-G rsa` = tipe RSA
  (biar menyerupai EK). Hasilnya disimpan ke file `primary.ctx`.
- `tpm2_evictcontrol -C o -c primary.ctx 0x81010001` → **tempel** gembok itu
  permanen di laci `0x81010001`. Harus muncul tulisan `persisted`.

Hasil: pembaca laci `0x81010001` kini melihat kunci yang berbeda. **EK (nomor
rangka asli) TIDAK berubah.** Berhenti di sini kalau cuma itu yang kamu mau,
lalu lanjut ke Langkah 4.

### Langkah 3B — Metode B (CHANGEEPS): benar-benar ganti EK

> **Jangan jalankan Langkah 3A dulu** — akan bentrok di laci `0x81010001`
> (lihat Bagian 3). Dan ingat kotak firmware: di sebagian board perintah pertama
> di bawah bisa **gagal** karena izin platform dikunci firmware — itu wajar,
> bukan salahmu, dan di board itu Metode B memang tidak bisa.

```
tpm2_changeeps
tpm2_createek -c 0x81010001 -G rsa -u ek.pub
```

Baris per baris:

- `tpm2_changeeps` → mengaduk **benih endorsement** baru. **Sejak sini EK lama
  benar-benar berganti.** Kalau keluar error soal *platform authorization* /
  *hierarchy*, berarti firmware board-mu mengunci izin platform → metode ini
  tidak bisa jalan di board itu (itu perilaku firmware, bukan kesalahanmu).
- `tpm2_createek -c 0x81010001 -G rsa -u ek.pub` → mencetak EK **baru** (turunan
  benih baru) dan menaruhnya di laci `0x81010001`. `-u ek.pub` menyimpan bagian
  publiknya ke file, untuk kamu periksa.
  - Kalau muncul error "handle sudah terisi" (karena pernah menjalankan Langkah
    3A): kosongkan dulu lacinya dengan `tpm2_evictcontrol -C o -c 0x81010001`,
    baru ulangi perintah `tpm2_createek` di atas.
- (Opsional) urusan sertifikat: lihat Bagian 4 — ingat akta baru **tidak**
  bertanda tangan pabrik asli.

### Kalau `tpm2_changeeps` gagal: `0x9A2` authorization failure

Kalau muncul `ERROR: ... Esys_ChangeEPS(0x9A2) ... authorization failure`, artinya
**izin platform tidak terbuka** — firmware board-mu memasang kunci rahasia untuk
hierarki platform saat boot. Ini persis kasus firmware yang disebut di atas, dan
**bukan salah ketikmu**. Urutan yang bisa dicoba:

1. **Pastikan kamu sudah lewat Langkah 0 dan 1**, bukan langsung boot Linux lalu
   mengetik perintah. Khususnya lakukan **BIOS "TPM Clear"** lalu **boot langsung
   ke Linux** — pada sebagian board, izin platform kosong tepat setelah clear.
   (Dan **amankan recovery key BitLocker dulu** sebelum clear, Langkah 0, supaya
   Windows tidak terkunci.)
2. **Jangan biarkan Windows menyala** di antara BIOS clear dan percobaan ini; kalau
   Windows sempat jalan, ia mengubah state TPM lagi.
3. **Kalau tetap `0x9A2`:** firmware board/mesin ini memang **mengunci hierarki
   platform**, sehingga **Metode B (ganti EK) tidak bisa di mesin ini** — ini di
   luar kendali tpm2-tools, dan jadi alasan ganti EK sering butuh jasa spesialis
   yang tahu board mana yang bisa. **Metode A tetap jalan** (untuk pemeriksa yang
   membaca laci).

> **Penting: BIOS "TPM Clear" TIDAK membuka izin platform.** Clear hanya mereset
> benih storage dan izin owner/endorsement/lockout; **izin platform diatur ulang
> oleh firmware di setiap boot dan tidak tersentuh oleh Clear** (sudah dicek ke
> spec TPM). Jadi di board yang firmware-nya mengunci izin platform, `0x9A2` akan
> tetap muncul walaupun kamu sudah BIOS clear lalu boot langsung ke Linux.
>
> Ini terkonfirmasi di lapangan pada beberapa board **ASRock (AMI BIOS)** — baik
> dengan **Intel PTT** maupun **AMD fTPM**, error-nya sama persis `0x9A2`. Artinya
> yang mengunci adalah **firmware motherboard**, bukan merek CPU/TPM-nya. Di board
> semacam ini, Metode B tidak bisa dijalankan dari OS; yang tersisa adalah Metode A
> (timpa laci) dengan segala batasannya.

Catatan perintah: jalankan `tpm2_readpublic ...` dan `sha256sum ...` sebagai **dua
baris perintah terpisah**. Kalau ditulis dalam satu baris, `tpm2_readpublic` akan
menolak dengan *"Got arguments but the tool takes no arguments"*.

### Langkah 3C — Cek apakah EK berubah (SESUDAH)

Masih di Debian, ambil lagi sidik jari EK lalu bandingkan dengan yang tadi:

```
sudo tpm2_createek -c ek_sesudah.ctx -G rsa
sudo tpm2_readpublic -c ek_sesudah.ctx -f pem -o ek_sesudah.pem
sha256sum ek_sebelum.pem ek_sesudah.pem
```

Perhatikan dua angka sha256 yang keluar:

- **Dua angka BERBEDA** → EK benar-benar berganti. **Metode B berhasil.**
- **Dua angka SAMA** → EK tidak berubah (ini yang terjadi pada **Metode A**).

Mau lihat apa yang sekarang menghuni laci `0x81010001`? Jalankan:

```
sudo tpm2_readpublic -c 0x81010001 -f pem
```

- Setelah **Metode A**: isi laci ini = kunci storage (beda dari EK), **tapi**
  sidik jari EK (`ek_sesudah.pem`) tetap **sama** dengan sebelumnya → bukti A cuma
  menimpa laci, EK asli utuh.
- Setelah **Metode B**: isi laci ini = EK baru, **dan** sidik jari EK berubah →
  bukti EK betul-betul ganti.

### Langkah 4 — Selesai dan kembali ke Windows

1. Matikan Debian: ketik `poweroff`. Cabut USB.
2. Nyalakan PC, masuk Windows.
3. BitLocker mungkin minta **recovery key 48 digit** sekali (karena TPM berubah)
   → masukkan key yang tadi kamu simpan di Langkah 0.
4. Nyalakan lagi proteksi BitLocker:

   ```
   manage-bde -protectors -enable C:
   ```

5. Cek hasil: buka `tpm.msc` → Status harus **"The TPM is ready for use."**

### Kenapa EK hash berubah setelah Metode A

Ini pertanyaan yang sangat wajar, dan jawabannya menyatukan semua di atas. Kamu
menjalankan Metode A, lalu "EK hash" yang dibaca pemeriksa-mu **berubah** —
padahal panduan ini bilang "Metode A tidak mengubah EK". **Dua-duanya benar.**
Kuncinya: "EK asli" dan "isi laci `0x81010001`" itu **dua hal berbeda**.

- **EK asli** (diturunkan dari benih endorsement) **tidak berubah** oleh Metode A.
  `tpm2_clear` tidak menyentuh benih endorsement. Kalau EK diturunkan ulang
  (`tpm2_createek`), ia muncul sama persis.
- **Isi laci `0x81010001`** **berubah** oleh Metode A. Perintahnya memang sengaja
  menimpa laci itu: `tpm2_clear` mengosongkannya, lalu `tpm2_createprimary` +
  `tpm2_evictcontrol` menaruh **kunci storage baru** di sana.

Jadi kalau pemeriksa-mu menghitung "EK hash" dengan cara **membaca kunci di laci
`0x81010001`** (ini cara paling umum), ia melihat kunci baru sehingga **hash-nya
berubah** — bagimu "berhasil". Tapi yang berubah **isi laci**, bukan EK asli.

**Catatan penting:** kunci yang Metode A taruh di laci itu adalah **kunci storage**
(jenis template-nya beda dari EK). Jadi:

- Pemeriksa yang cuma mem-hash kunci di laci akan **tertipu** (ini kasusmu).
- Pemeriksa yang memeriksa **jenis/template** kunci, atau menurunkan ulang **EK
  asli**, atau memvalidasi **sertifikat pabrik** **tidak tertipu** — sertifikat EK
  di NV masih mengesahkan EK lama, jadi ketahuan tidak cocok.

**Cek sendiri (AMAN, read-only, tidak mengubah apa pun)** — bandingkan EK asli vs
isi laci:

```bash
# 1. EK ASLI, diturunkan dari hierarki endorsement (transient, TIDAK ditaruh di laci):
sudo tpm2_createek -G rsa -c ek_true.ctx -u ek_true.pub

# 2. Isi laci 0x81010001 yang sekarang (yang ditimpa Metode A):
sudo tpm2_readpublic -c 0x81010001 -o slot.pub

# 3. Bandingkan:
sha256sum ek_true.pub slot.pub
```

- **Hash BEDA** berarti laci berisi kunci storage, bukan EK asli, jadi Metode A
  cuma menimpa laci (EK asli tetap). Ini yang paling mungkin terjadi padamu.
- **Hash SAMA** berarti perlu diselidiki lebih jauh (lihat catatan firmware di
  bawah).

**Dua kejujuran penting:**

1. **Hasil Metode A bisa rapuh.** Kalau Windows menyala dan mem-provisioning ulang
   TPM, isi laci `0x81010001` bisa berubah lagi — jadi "berhasil" sekarang belum
   tentu menetap.
2. **AMD fTPM itu firmware tertutup.** Spec TPM menyatakan `clear` tidak mengubah
   EK asli, dan mekanisme "timpa laci" sudah cukup menjelaskan apa yang kamu lihat
   tanpa perlu mengasumsikan firmware menyimpang. Tapi karena kode fTPM AMD tidak
   bisa dibaca dari luar, tak ada yang bisa memastikan 100% ia tidak meregenerasi
   EK saat clear. Cek `sha256sum` di atas-lah yang memberi jawaban untuk mesinmu.

### Soal handle `0x81010001` — alamat, bukan nilai yang diacak

Anggap `0x81010001` itu **nomor alamat/laci**, bukan isinya. Ia cuma menandai
*di mana* sebuah kunci disimpan di dalam TPM, bukan *kunci apa*-nya.

- **Kenapa harus `0x81010001`?** Karena itu **alamat baku (konvensi TCG)** tempat
  **EK RSA** biasa "tinggal". Program pemeriksa membaca EK dengan melihat alamat
  ini. Kalau kamu taruh kunci di alamat acak lain, pemeriksa yang mengintip
  `0x81010001` tidak akan menemukannya. (EK tipe ECC pakai alamat `0x81010002`.)
- **Bisa diacak?** **Alamatnya tidak** — ia memang harus `0x81010001` supaya
  pembaca menemukannya. Yang **berubah/baru** itu **isinya** (kunci EK), dan itu
  datang dari benih endorsement yang diacak oleh `tpm2_changeeps`. Jadi: **alamat
  tetap, isi yang baru.**
- Analogi: kamu tidak mengganti nomor rumah biar terlihat beda; kamu mengganti
  penghuninya. Nomornya tetap `0x81010001` supaya tamu (pemeriksa) datang ke
  pintu yang benar.
- Secara teknis TPM punya banyak alamat persistent (kira-kira rentang
  `0x81000000`–`0x81FFFFFF`), dan kamu BISA menaruh kunci di alamat lain — tapi
  itu untuk keperluan lain, bukan untuk "menjadi EK" di mata pemeriksa.

### Kenapa komunitas malah memilih Metode A, dan apakah mereka salah

Pertanyaan bagus. Jawabannya: **komunitas tidak "salah" — mereka memilih jalan
yang lebih gampang dan lebih tahan banting**, karena untuk sasaran mereka itu
sudah cukup. Tiga alasannya:

1. **Metode A jalan di hampir semua PC; Metode B sering gagal.** Metode A cuma
   butuh kunci lockout/owner yang sudah dikosongkan BIOS clear — nyaris selalu
   berhasil. Metode B butuh **izin platform**, yang (seperti sudah dibahas) sering
   **dikunci firmware** sehingga gagal di banyak board. Untuk tutorial massal ke
   ribuan orang dengan hardware beragam, A yang "pokoknya jalan" lebih aman
   dipilih.
2. **Untuk sasaran mereka, A sudah cukup.** Banyak pemeriksa HWID cuma membaca
   kunci di laci `0x81010001`, tidak memverifikasi sertifikat pabrik sampai akar.
   Menimpa laci itu (Metode A) sudah membuat pemeriksa seperti itu melihat "mesin
   baru". Jadi A menyelesaikan tujuan praktis mereka tanpa ribet.
3. **A lebih kecil risikonya** — tidak mengutak-atik hierarki endorsement dan
   lebih kecil peluang meninggalkan TPM dalam keadaan aneh.

**Lalu kapan mereka keliru?** Hanya kalau mereka **mengklaim "ini mengganti EK /
serial TPM-mu".** Itu tidak benar — Metode A tidak pernah menyentuh EK. Jadi
melawan pemeriksa yang membaca **EK asli** (atau attestation penuh), Metode A
**gagal**, dan hanya Metode B yang berhasil.

**Bukti langsung dari kode repo** — kenapa hanya B yang benar-benar ganti EK:

- **Metode A tidak pernah menyentuh EK:**
  - `Clear.c` (kode referensi TPM 2.0): `TPM2_Clear` cuma mengacak ulang benih
    **storage** (`CryptGenerateRandom(PRIMARY_SEED_SIZE, gp.SPSeed.t.buffer)`);
    menyisir seluruh fungsi, **nol** baris yang menyentuh benih endorsement.
  - `man tpm2_createprimary` + `man tpm2_evictcontrol`: `-C o` = `TPM_RH_OWNER`
    (hierarki owner/storage), **bukan** endorsement — jadi gembok yang dibuat lalu
    ditempel di `0x81010001` itu kunci storage, bukan EK.
- **Hanya Metode B yang mengganti EK:**
  - `lib/tpm2.c`: `tpm2_changeeps` memanggil
    `Esys_ChangeEPS(ectx, ESYS_TR_RH_PLATFORM, ...)` — mengganti **benih
    endorsement (EPS)**.
  - `tpm2_createek.c`: EK dibuat sebagai primary di `TPM2_RH_ENDORSEMENT`, yaitu
    **diturunkan dari benih endorsement**; ganti benih itu lewat `changeeps` →
    EK ikut berganti.

Kesimpulan jujur: **kalau tujuanmu benar-benar mengganti EK, Metode B
satu-satunya yang melakukannya** (terbukti dari kode). Metode A bukan "salah" —
ia alat untuk tujuan yang lebih ringan dan lebih portabel, tapi memang **bukan**
pengganti EK. Cara paling pasti membuktikannya: bandingkan sidik jari EK di
Langkah 2b vs 3C.

---

## Lampiran A — Daftar fungsi tpm2-tools yang disebut di sini

"Kamus" singkat fungsi/perintah yang muncul di panduan ini: apa tugasnya dan
apakah ia menyentuh EK. Ini **penjelasan fungsi, bukan urutan langkah** untuk
dijalankan.

| Fungsi | Tugasnya (bahasa sederhana) | Menyentuh EK? |
| --- | --- | --- |
| `tpm2_clear` | Mereset TPM: ganti benih storage, kosongkan kunci auth (owner/endorsement/lockout) | Tidak |
| `tpm2_createprimary` | Membuat "kunci utama" (mis. SRK) di sebuah hierarki, diturunkan dari benih hierarki itu | Tidak (di hierarki owner/storage) |
| `tpm2_evictcontrol` | Menyimpan atau menghapus key secara permanen di "laci" (persistent handle) | Tidak |
| `tpm2_readpublic` | Membaca bagian publik sebuah key, menyimpannya ke file | Tidak (hanya membaca) |
| `tpm2_changeeps` | Mengganti benih endorsement (EPS) dengan yang baru dari RNG | **Ya** (EK ikut baru) |
| `tpm2_createek` | Mencetak EK dari benih endorsement yang berlaku saat ini | Mewujudkan EK (nilainya ikut EPS saat itu) |
| `tpm2_getekcertificate` | Mengambil "akta" (sertifikat EK) dari NV atau server pabrik | Tidak (hanya ambil sertifikat) |
| `tpm2_nvwrite` / `tpm2_nvread` | Menulis / membaca data di indeks NV (mis. tempat sertifikat EK, `0x01C00002`) | Tidak langsung (menata sertifikat, bukan EK) |
| `openssl rand` | (Bukan tpm2) Membuat angka acak | Tidak |

Inti yang perlu diingat: **hanya `tpm2_changeeps` (dibantu `tpm2_createek`) yang
benar-benar mengubah EK.** Sisanya bermain di level gembok/laci, atau hanya
membaca/menyalin.

---

## Lampiran B — OS yang bisa menjalankan tpm2-tools

Semua metode di atas menjalankan `tpm2` dari **Linux** — ini sebabnya. Menurut
dokumentasi resmi tpm2-tools (INSTALL.md) dan daftar OS yang diuji di CI-nya:

- **Didukung dan diuji rutin:** **Linux** — distro yang muncul di CI: Ubuntu
  (22.04 / 24.04 / 26.04), Fedora, openSUSE Leap, Arch Linux, dan NixOS;
  termasuk arsitektur **ARM** (arm32/arm64), bukan cuma PC biasa. Juga
  **FreeBSD** (ada CI khusus FreeBSD; NetBSD pernah mendapat perbaikan
  kompatibilitas).
- **Tidak didukung sebagai target:** **Windows dan macOS** — tidak ada di
  dokumentasi maupun CI. Komentar di source-nya sendiri (`tpm2_tool.c`) bahkan
  menyebut sistem "linux/elf" jalan mulus, sedangkan "darwin dan windows tend to
  fall flat on their face". Jadi untuk menjalankan perintah `tpm2`, pakai
  **Linux** (atau FreeBSD).

Itulah kenapa panduan clear komunitas memakai **live USB Linux Mint**: Mint
berbasis Ubuntu, jadi tpm2-tools gampang dipasang (`sudo apt install
tpm2-tools`) dan langsung jalan tanpa compile.

Selain OS, dokumentasinya menyebut syarat lain:

- **Pustaka pendukung:** tpm2-tss (ESAPI), OpenSSL versi 1.1.0 ke atas, dan
  libcurl — semuanya sudah tersedia di repo paket Ubuntu/Mint.
- **Jalur ke TPM (TCTI):** perintah harus bisa "menyentuh" TPM lewat salah satu
  dari — **device** langsung (file `/dev/tpm0`), lewat **resource manager**
  (tpm2-abrmd), atau **simulator** (mssim, untuk latihan tanpa hardware asli).
