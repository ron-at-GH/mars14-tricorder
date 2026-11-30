// M.A.R.S. 14 - file page: list, download (streamed in chunks) and delete the files on the micro-SD.
// Runs in the web server task (4.5 KB stack): buffers and the page itself live on the heap.

#include "mars_files.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#include <vector>

#include "esp_http_server.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::mars_files {

static const char *const TAG = "mars_files";
static const char *const SD_DIR = "/sd/MARS14";
// programs for the guest mode (mars_gast): 8.3 names, uploaded to a temporary file first
static const char *const APP_DIR = "/sd/APPS";
static const char *const APP_TMP = "/sd/APPS/UPLOAD.TMP";
static const size_t MAX_APP = 0x7C0000;   // size of one OTA app slot

void MarsFiles::setup() {
  this->base_->init();
  this->base_->add_handler(this);
}

void MarsFiles::dump_config() { ESP_LOGCONFIG(TAG, "M.A.R.S. 14 file page: http://<device>/sd (files in %s)", SD_DIR); }

bool MarsFiles::canHandle(AsyncWebServerRequest *request) const {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(buf);
  return url.starts_with("/sd");
}

bool MarsFiles::valid_name_(const std::string &n) {
  if (n.empty() || n.size() > 40 || n[0] == '.') return false;
  for (char c : n)
    if (!(isalnum((unsigned char) c) || c == '.' || c == '_' || c == '-')) return false;
  return true;
}

bool MarsFiles::valid_app_(const std::string &n) {
  size_t punt = n.find('.');
  if (punt == std::string::npos || punt == 0 || punt > 8 || n.substr(punt) != ".BIN") return false;
  for (size_t i = 0; i < punt; i++)
    if (!(isupper((unsigned char) n[i]) || isdigit((unsigned char) n[i]) || n[i] == '_' || n[i] == '-')) return false;
  return true;
}

void MarsFiles::handleBody(AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total) {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = req->url_to(buf);
  if (!(url == "/sd/app")) return;
  if (index == 0) {   // a new upload
    if (this->up_fp_ != nullptr) fclose(this->up_fp_);
    this->up_fp_ = nullptr;
    this->up_klaar_ = 0;
    this->up_totaal_ = total;
    this->up_ok_ = this->mars_ != nullptr && this->mars_->sd_ok() && total > 0 && total <= MAX_APP;
    if (this->up_ok_) {
      mkdir(APP_DIR, 0777);
      this->up_fp_ = fopen(APP_TMP, "wb");
      this->up_ok_ = this->up_fp_ != nullptr;
    }
    ESP_LOGI(TAG, "program upload: %u bytes%s", (unsigned) total, this->up_ok_ ? "" : " - refused");
  }
  if (this->up_ok_ && this->up_fp_ != nullptr && len > 0) {
    if (fwrite(data, 1, len, this->up_fp_) != len) this->up_ok_ = false;
    this->up_klaar_ += len;
  }
  if (this->up_fp_ != nullptr && index + len >= total) {
    fclose(this->up_fp_);
    this->up_fp_ = nullptr;
  }
}

bool MarsFiles::busy_(const std::string &n) const {
  if (this->mars_->logging() && this->mars_->log_name() == n) return true;
  if (this->mars_->recording()) {
    char m[12];
    snprintf(m, sizeof(m), "M%d.WAV", this->mars_->rec_slot());
    if (n == m) return true;
  }
  return false;
}

void MarsFiles::handleRequest(AsyncWebServerRequest *req) {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = req->url_to(buf);
  if (this->mars_ == nullptr || !this->mars_->sd_ok()) {
    req->send(503, "text/plain; charset=utf-8", "M.A.R.S. 14: geen micro-SD gevonden");
    return;
  }
  std::string f = req->hasArg("f") ? req->arg("f") : "";
  if (url == "/sd/app") {   // end of a program upload (the body went through handleBody)
    std::string a = f;
    for (auto &c : a) c = toupper((unsigned char) c);
    if (this->up_fp_ != nullptr) {   // the body stopped halfway
      fclose(this->up_fp_);
      this->up_fp_ = nullptr;
      this->up_ok_ = false;
    }
    bool ok = this->up_ok_ && this->up_totaal_ > 0 && this->up_klaar_ == this->up_totaal_;
    this->up_ok_ = false;
    if (!valid_app_(a)) {
      remove(APP_TMP);
      req->send(400, "text/plain; charset=utf-8", "Ongeldige naam: maximaal 8 tekens (A-Z, 0-9, _ of -) en dan .BIN");
      return;
    }
    if (!ok) {
      remove(APP_TMP);
      req->send(400, "text/plain; charset=utf-8", "Upload mislukt (geen micro-SD, onvolledig of groter dan 7,75 MB).");
      return;
    }
    std::string doel = std::string(APP_DIR) + "/" + a;
    remove(doel.c_str());
    if (rename(APP_TMP, doel.c_str()) != 0) {
      req->send(500, "text/plain; charset=utf-8", "Opslaan op de micro-SD mislukt.");
      return;
    }
    ESP_LOGI(TAG, "program %s uploaded (%u bytes)", a.c_str(), (unsigned) this->up_klaar_);
    std::string m = a + " staat in /APPS (" + std::to_string(this->up_klaar_ / 1024) +
                    " KB). Op M.A.R.S.: INSTELLINGEN > SOFTWARE > VERNIEUWEN.";
    req->send(200, "text/plain; charset=utf-8", m.c_str());
    return;
  }
  if (url == "/sd/appdel") {
    std::string melding;
    if (!valid_app_(f)) melding = "Ongeldige naam.";
    else if (remove((std::string(APP_DIR) + "/" + f).c_str()) == 0) melding = f + " is uit /APPS gewist.";
    else melding = f + " kon niet gewist worden.";
    this->send_list_(req, melding);
    return;
  }
  if (url == "/sd/get") {
    if (!valid_name_(f)) { req->send(400, "text/plain", "ongeldige naam"); return; }
    this->send_file_(req, f);
    return;
  }
  if (url == "/sd/del") {
    std::string melding;
    if (!valid_name_(f)) melding = "Ongeldige naam.";
    else if (this->busy_(f)) melding = f + " is nu in gebruik (opname of registratie) en is niet gewist.";
    else if (remove((std::string(SD_DIR) + "/" + f).c_str()) == 0) {
      melding = f + " is gewist.";
      this->mars_->files_changed();
      ESP_LOGI(TAG, "deleted %s via the web page", f.c_str());
    } else melding = f + " kon niet gewist worden.";
    this->send_list_(req, melding);
    return;
  }
  this->send_list_(req, "");
}

void MarsFiles::send_file_(AsyncWebServerRequest *req, const std::string &name) {
  std::string path = std::string(SD_DIR) + "/" + name;
  FILE *fp = fopen(path.c_str(), "rb");
  if (fp == nullptr) { req->send(404, "text/plain", "bestand niet gevonden"); return; }
  const char *type = "application/octet-stream";
  std::string ext = name.size() > 4 ? name.substr(name.size() - 4) : "";
  if (ext == ".WAV" || ext == ".wav") type = "audio/wav";
  else if (ext == ".CSV" || ext == ".csv") type = "text/csv";
  else if (ext == ".BMP" || ext == ".bmp") type = "image/bmp";
  httpd_req_t *r = *req;
  httpd_resp_set_type(r, type);
  std::string disp = "attachment; filename=\"" + name + "\"";
  httpd_resp_set_hdr(r, "Content-Disposition", disp.c_str());
  char *b = (char *) malloc(4096);
  if (b == nullptr) { fclose(fp); req->send(500, "text/plain", "geen geheugen"); return; }
  size_t n, total = 0;
  while ((n = fread(b, 1, 4096, fp)) > 0) {
    if (httpd_resp_send_chunk(r, b, n) != ESP_OK) break;   // browser stopped
    total += n;
  }
  httpd_resp_send_chunk(r, nullptr, 0);
  free(b);
  fclose(fp);
  ESP_LOGI(TAG, "sent %s (%u bytes)", name.c_str(), (unsigned) total);
}

void MarsFiles::send_list_(AsyncWebServerRequest *req, const std::string &melding) {
  struct Entry {
    std::string name;
    long size;
    time_t mtime = 0;   // date/time of the file on the card (FAT stamp from the clock)
  };
  std::vector<Entry> files;
  DIR *d = opendir(SD_DIR);
  if (d != nullptr) {
    struct dirent *e;
    while ((e = readdir(d)) != nullptr) {
      if (e->d_type == DT_DIR) continue;
      struct stat st;
      std::string p = std::string(SD_DIR) + "/" + e->d_name;
      bool ok = stat(p.c_str(), &st) == 0;
      files.push_back({e->d_name, ok ? (long) st.st_size : -1, ok ? st.st_mtime : 0});
    }
    closedir(d);
  }
  // newest first; equal times (or no time) by name
  std::sort(files.begin(), files.end(), [](const Entry &a, const Entry &b) {
    return a.mtime != b.mtime ? a.mtime > b.mtime : a.name < b.name;
  });

  std::string h;
  h.reserve(2048 + files.size() * 260);
  h += "<!doctype html><html lang=nl><head><meta charset=utf-8>"
       "<meta name=viewport content='width=device-width,initial-scale=1'><title>M.A.R.S. 14 bestanden</title><style>"
       "body{background:#000;color:#fc9;font-family:Antonio,'Arial Narrow',Arial,sans-serif;margin:0;padding:16px}"
       "h1{color:#f90;letter-spacing:2px;margin:0 0 4px}.bar{height:10px;background:#c9c;border-radius:5px;margin:8px 0 16px}"
       "table{border-collapse:collapse;width:100%;max-width:760px}td,th{padding:7px 8px;text-align:left}"
       "th{color:#99f;font-weight:600;border-bottom:2px solid #99f}tr:nth-child(even){background:#1c1c26}"
       "a{color:#000;background:#f90;border-radius:12px;padding:3px 12px;text-decoration:none;font-weight:700}"
       "a.wis{background:#c66}.m{background:#1c1c26;border-left:6px solid #9c6;padding:8px 12px;margin:0 0 14px;color:#fff}"
       ".r{text-align:right}.b{color:#c66}</style></head><body><h1>M.A.R.S. 14 &middot; BESTANDEN</h1><div class=bar></div>";
  if (!melding.empty()) h += "<div class=m>" + melding + "</div>";
  char tmp[160];
  float vrij = this->mars_->free_mb_cached();   // counted in the background by mars_audio
  snprintf(tmp, sizeof(tmp), "<p>%u bestanden in /MARS14 &middot; vrij op de kaart: %s</p>", (unsigned) files.size(),
           vrij < 0 ? "wordt geteld..." : (std::to_string((int) vrij) + " MB").c_str());
  h += tmp;
  h += "<table><tr><th>BESTAND</th><th>DATUM</th><th class=r>GROOTTE</th><th></th><th></th></tr>";
  for (const auto &f : files) {
    char datum[24] = "&ndash;";   // no (valid) date: written before the clock was set
    struct tm t;
    if (f.mtime > 0 && localtime_r(&f.mtime, &t) != nullptr && t.tm_year + 1900 >= 2025)
      strftime(datum, sizeof(datum), "%d-%m-%Y %H:%M", &t);
    if (f.size < 0) snprintf(tmp, sizeof(tmp), "?");
    else if (f.size >= 1048576) snprintf(tmp, sizeof(tmp), "%.1f MB", f.size / 1048576.0);
    else snprintf(tmp, sizeof(tmp), "%.1f KB", f.size / 1024.0);
    h += "<tr><td>" + f.name + "</td><td>" + datum + "</td><td class=r>" + tmp + "</td><td><a href='/sd/get?f=" + f.name + "'>DOWNLOAD</a></td><td>";
    if (this->busy_(f.name)) h += "<span class=b>IN GEBRUIK</span>";
    else h += "<a class=wis href='/sd/del?f=" + f.name + "' onclick=\"return confirm('" + f.name + " wissen?')\">WIS</a>";
    h += "</td></tr>";
  }
  h += "</table>";
  // ---- programs for the guest mode ----
  std::vector<Entry> apps;
  DIR *ad = opendir(APP_DIR);
  if (ad != nullptr) {
    struct dirent *e;
    while ((e = readdir(ad)) != nullptr) {
      if (e->d_type == DT_DIR) continue;
      struct stat st;
      std::string p = std::string(APP_DIR) + "/" + e->d_name;
      apps.push_back({e->d_name, stat(p.c_str(), &st) == 0 ? (long) st.st_size : -1});
    }
    closedir(ad);
  }
  std::sort(apps.begin(), apps.end(), [](const Entry &a, const Entry &b) { return a.name < b.name; });
  h += "<h1 style='margin-top:28px'>PROGRAMMA'S &middot; GASTMODUS</h1><div class=bar style='background:#99f'></div>"
       "<p>/APPS op de kaart &middot; starten op M.A.R.S.: INSTELLINGEN &gt; SOFTWARE</p>"
       "<table><tr><th>PROGRAMMA</th><th class=r>GROOTTE</th><th></th></tr>";
  for (const auto &f : apps) {
    snprintf(tmp, sizeof(tmp), "%.1f KB", f.size / 1024.0);
    h += "<tr><td>" + f.name + "</td><td class=r>" + tmp + "</td><td>";
    if (valid_app_(f.name))
      h += "<a class=wis href='/sd/appdel?f=" + f.name + "' onclick=\"return confirm('" + f.name + " wissen?')\">WIS</a>";
    h += "</td></tr>";
  }
  h += R"(</table><p><input type=file id=pf accept=.bin> NAAM <input id=pn maxlength=8 size=9 placeholder=PROGB>.BIN
<a href=# onclick='up();return false'>UPLOADEN</a> <span id=ps></span></p>
<p style='color:#556'>Neem de <b>.ota.bin</b> uit de ESPHome-build (niet factory.bin). Namen: max. 8 tekens.</p>
<script>
document.getElementById('pf').onchange=function(){var n=this.files[0].name.replace(/(\.ota)?\.bin$/i,'').replace(/[^A-Za-z0-9_-]/g,'').toUpperCase().slice(0,8);document.getElementById('pn').value=n;};
function up(){var f=document.getElementById('pf').files[0],n=document.getElementById('pn').value.toUpperCase(),s=document.getElementById('ps');
if(!f||!n){s.textContent='Kies een bestand en een naam.';return;}s.textContent='Bezig ...';
fetch('/sd/app?f='+n+'.BIN',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:f})
.then(function(r){return r.text();}).then(function(t){s.textContent=t;setTimeout(function(){location.href='/sd';},2500);})
.catch(function(e){s.textContent='Mislukt: '+e;});}
</script>)";
  h += "<p style='color:#556'>REG = registratie &middot; GRAF = grafiek-export &middot; SPEC = spectrum &middot; "
       "M1-M6 = opnames &middot; IR = warmtebeelden</p></body></html>";
  req->send(200, "text/html; charset=utf-8", h.c_str());
}

}  // namespace esphome::mars_files
