#include "UiText.h"

#include "SettingsMenu.h"

namespace {

const char *const kText[kLanguageCount][static_cast<int>(TextId::Count)] = {
  {"Settings", "Light", "Time", "Weather", "WiFi", "System", "Nightlight", "Frontlight", "Front mode", "Timezone", "DST rule", "12/24", "On", "Off", "Auto", "Manual", "City", "Setup", "Reset", "Language", "Units", "Invert colors", "Via smartphone", "On this clock", "Yes", "No", "Delete", "Done", "Network", "Password", "Place", "Waiting", "Connected", "Failed", "Connecting", "No networks", "Press and hold to go back", "Shift", "Update", "Update (OTA)", "Install", "Reinstall", "Up to date", "Update via phone", "No release", "No file", "Network", "HTTPS only", "Busy", "Too large", "Write failed", "Wrong file", "Currently installed", "new", "Scan the code", "Red", "Green", "Blue", "Color", "Factory reset"},
  {"Einstellungen", "Licht", "Zeit", "Wetter", "WLAN", "System", "Nachtlicht", "Frontlicht", "Lichtmodus", "Zeitzone", "Sommerzeit Regel", "12/24", "An", "Aus", "Auto", "Manuell", "Ort", "Einrichten", "Reset", "Sprache", "Einheit", "Farben invertieren", "Über Smartphone", "Über diese Uhr", "Ja", "Nein", "Löschen", "Fertig", "Netzwerk", "Passwort", "Ort", "Warten", "Verbunden", "Fehlgeschlagen", "Verbinde", "Kein Netz", "Gedrückt halten führt zurück", "Groß", "Update", "Update (OTA)", "Installieren", "Neu installieren", "Aktuell", "Update über Smartphone", "Keine Veröffentlichung", "Keine Datei", "Netzwerk", "Nur HTTPS", "Belegt", "Zu groß", "Schreibfehler", "Falsche Datei", "Aktuell installiert", "neu", "Code scannen", "Rot", "Grün", "Blau", "Farbe", "Werkseinstellungen"},
  {"Réglages", "Lumière", "Heure", "Météo", "WiFi", "Système", "Veilleuse", "Éclairage", "Mode lumière", "Fuseau", "Règle d'été", "12/24", "Marche", "Arrêt", "Auto", "Manuel", "Ville", "Régler", "Reset", "Langue", "Unités", "Inverser les couleurs", "Par smartphone", "Sur cette horloge", "Oui", "Non", "Effacer", "OK", "Réseau", "Mot de passe", "Lieu", "Attente", "Connecté", "Échec", "Connexion", "Aucun réseau", "Maintenir pour revenir", "Maj", "Mise à jour", "Mise à jour (OTA)", "Installer", "Réinstaller", "À jour", "Mise à jour par téléphone", "Aucune version", "Aucun fichier", "Réseau", "HTTPS seulement", "Occupé", "Trop gros", "Écriture", "Mauvais fichier", "Version installée", "nouveau", "Scannez le code", "Rouge", "Vert", "Bleu", "Couleur", "Réglages d'usine"},
  {"Ajustes", "Luz", "Hora", "Tiempo", "WiFi", "Sistema", "Luz noche", "Frontal", "Modo luz", "Zona", "Regla de verano", "12/24", "Activo", "Apagado", "Auto", "Manual", "Ciudad", "Ajuste", "Reset", "Idioma", "Unidades", "Invertir colores", "Por smartphone", "En este reloj", "Sí", "No", "Borrar", "Listo", "Red", "Clave", "Lugar", "Espera", "Conectado", "Fallo", "Conectando", "Sin redes", "Mantén pulsado para volver", "Mayús", "Actualizar", "Actualizar (OTA)", "Instalar", "Reinstalar", "Al día", "Actualizar con el móvil", "Sin versión", "Sin archivo", "Red", "Solo HTTPS", "Ocupado", "Demasiado grande", "Error al escribir", "Archivo incorrecto", "Instalada ahora", "nueva", "Escanea el código", "Rojo", "Verde", "Azul", "Color", "Ajustes de fábrica"},
  {"Impostazioni", "Luce", "Ora", "Meteo", "WiFi", "Sistema", "Notte", "Frontale", "Modo luce", "Fuso", "Regola estate", "12/24", "Acceso", "Spento", "Auto", "Manuale", "Città", "Regola", "Reset", "Lingua", "Unità", "Inverti colori", "Da smartphone", "Su questo orologio", "Sì", "No", "Cancella", "OK", "Rete", "Password", "Luogo", "Attesa", "Connesso", "Errore", "Connetto", "Nessuna rete", "Tieni premuto per tornare", "Maiusc", "Aggiorna", "Aggiorna (OTA)", "Installa", "Reinstalla", "Aggiornato", "Aggiorna da telefono", "Nessuna versione", "Nessun file", "Rete", "Solo HTTPS", "Occupato", "Troppo grande", "Scrittura", "File errato", "Installata ora", "nuova", "Scansiona il codice", "Rosso", "Verde", "Blu", "Colore", "Valori di fabbrica"},
  {"Definições", "Luz", "Hora", "Tempo", "WiFi", "Sistema", "Luz noite", "Frontal", "Modo luz", "Fuso", "Regra de verão", "12/24", "Ligado", "Desligado", "Auto", "Manual", "Cidade", "Ajuste", "Reset", "Idioma", "Unidades", "Inverter cores", "Pelo smartphone", "Neste relógio", "Sim", "Não", "Apagar", "OK", "Rede", "Senha", "Local", "Espera", "Ligado", "Falhou", "A ligar", "Sem redes", "Mantém premido para voltar", "Maiús", "Atualizar", "Atualizar (OTA)", "Instalar", "Reinstalar", "Atual", "Atualizar pelo telemóvel", "Sem versão", "Sem ficheiro", "Rede", "Só HTTPS", "Ocupado", "Demasiado grande", "Erro ao gravar", "Ficheiro errado", "Instalada agora", "nova", "Lê o código", "Vermelho", "Verde", "Azul", "Cor", "Definições de fábrica"},
  {"Instellingen", "Licht", "Tijd", "Weer", "WiFi", "Systeem", "Nachtlamp", "Voorlicht", "Lichtmodus", "Tijdzone", "Zomertijdregel", "12/24", "Aan", "Uit", "Auto", "Handmatig", "Plaats", "Instellen", "Reset", "Taal", "Eenheid", "Kleuren omkeren", "Via smartphone", "Op deze klok", "Ja", "Nee", "Wissen", "Klaar", "Netwerk", "Wachtwoord", "Plaats", "Wachten", "Verbonden", "Mislukt", "Verbinden", "Geen netwerk", "Ingedrukt houden om terug te gaan", "Hoofd", "Bijwerken", "Bijwerken (OTA)", "Installeren", "Opnieuw", "Actueel", "Bijwerken via telefoon", "Geen versie", "Geen bestand", "Netwerk", "Alleen HTTPS", "Bezet", "Te groot", "Schrijffout", "Verkeerd bestand", "Nu geïnstalleerd", "nieuw", "Scan de code", "Rood", "Groen", "Blauw", "Kleur", "Fabrieksinstellingen"},
  {"Ustawienia", "Światło", "Czas", "Pogoda", "WiFi", "System", "Nocne", "Oświetlenie", "Tryb światła", "Strefa", "Reguła letnia", "12/24", "Wł.", "Wył.", "Auto", "Ręczny", "Miasto", "Ustaw", "Reset", "Język", "Jednostki", "Odwróć kolory", "Przez smartfon", "Na tym zegarze", "Tak", "Nie", "Usuń", "Gotowe", "Sieć", "Hasło", "Miejsce", "Czekam", "Połączono", "Błąd", "Łączę", "Brak sieci", "Przytrzymaj, aby wrócić", "Duże", "Aktualizuj", "Aktualizuj (OTA)", "Instaluj", "Ponownie", "Aktualny", "Aktualizuj telefonem", "Brak wersji", "Brak pliku", "Sieć", "Tylko HTTPS", "Zajęte", "Za duży", "Błąd zapisu", "Zły plik", "Teraz zainstalowana", "nowa", "Skanuj kod", "Czerwony", "Zielony", "Niebieski", "Kolor", "Ustawienia fabryczne"},
  {"Inställningar", "Ljus", "Tid", "Väder", "WiFi", "System", "Nattlampa", "Frontljus", "Ljusläge", "Tidszon", "Sommartidsregel", "12/24", "På", "Av", "Auto", "Manuell", "Ort", "Inställning", "Reset", "Språk", "Enhet", "Invertera färger", "Via smartphone", "På den här klockan", "Ja", "Nej", "Radera", "Klar", "Nätverk", "Lösenord", "Plats", "Väntar", "Ansluten", "Misslyckades", "Ansluter", "Inget nät", "Håll intryckt för att gå tillbaka", "Vers", "Uppdatera", "Uppdatera (OTA)", "Installera", "Ominstallera", "Aktuell", "Uppdatera via telefon", "Ingen version", "Ingen fil", "Nätverk", "Bara HTTPS", "Upptagen", "För stor", "Skrivfel", "Fel fil", "Installerad nu", "ny", "Skanna koden", "Röd", "Grön", "Blå", "Färg", "Fabriksinställningar"},
  {"Indstillinger", "Lys", "Tid", "Vejr", "WiFi", "System", "Natlys", "Frontlys", "Lysfunktion", "Tidszone", "Sommertidsregel", "12/24", "Til", "Fra", "Auto", "Manuel", "By", "Opsætning", "Reset", "Sprog", "Enhed", "Invertér farver", "Via smartphone", "På dette ur", "Ja", "Nej", "Slet", "Færdig", "Netværk", "Adgangskode", "Sted", "Venter", "Forbundet", "Fejlede", "Forbinder", "Intet net", "Hold inde for at gå tilbage", "Store", "Opdater", "Opdater (OTA)", "Installer", "Geninstaller", "Aktuel", "Opdater via telefon", "Ingen version", "Ingen fil", "Netværk", "Kun HTTPS", "Optaget", "For stor", "Skrivefejl", "Forkert fil", "Installeret nu", "ny", "Scan koden", "Rød", "Grøn", "Blå", "Farve", "Fabriksindstillinger"},
  {"Innstillinger", "Lys", "Tid", "Vær", "WiFi", "System", "Nattlys", "Frontlys", "Lysmodus", "Tidssone", "Sommertidsregel", "12/24", "På", "Av", "Auto", "Manuell", "Sted", "Oppsett", "Reset", "Språk", "Enhet", "Inverter farger", "Via smarttelefon", "På denne klokken", "Ja", "Nei", "Slett", "Ferdig", "Nettverk", "Passord", "Sted", "Venter", "Tilkoblet", "Feilet", "Kobler til", "Ingen nett", "Hold inne for å gå tilbake", "Store", "Oppdater", "Oppdater (OTA)", "Installer", "På nytt", "Oppdatert", "Oppdater via telefon", "Ingen versjon", "Ingen fil", "Nettverk", "Bare HTTPS", "Opptatt", "For stor", "Skrivefeil", "Feil fil", "Installert nå", "ny", "Skann koden", "Rød", "Grønn", "Blå", "Farge", "Fabrikkinnstillinger"},
  {"Asetukset", "Valo", "Aika", "Sää", "WiFi", "Järjestelmä", "Yövalo", "Etovalo", "Valotila", "Aikavyöhyke", "Kesäaikasääntö", "12/24", "Päällä", "Pois", "Auto", "Käsi", "Paikka", "Asetus", "Reset", "Kieli", "Yksikkö", "Käännä värit", "Puhelimella", "Tällä kellolla", "Kyllä", "Ei", "Poista", "Valmis", "Verkko", "Salasana", "Paikka", "Odottaa", "Yhdistetty", "Epäonnistui", "Yhdistää", "Ei verkkoja", "Pidä painettuna palataksesi", "Isot", "Päivitä", "Päivitä (OTA)", "Asenna", "Uudelleen", "Ajantasalla", "Päivitä puhelimella", "Ei versiota", "Ei tiedostoa", "Verkko", "Vain HTTPS", "Varattu", "Liian suuri", "Kirjoitusvirhe", "Väärä tiedosto", "Asennettu nyt", "uusi", "Skannaa koodi", "Punainen", "Vihreä", "Sininen", "Väri", "Tehdasasetukset"},
};

const char *const kMonths[kLanguageCount][12] = {
  {"JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"},
  {"JANUAR", "FEBRUAR", "MÄRZ", "APRIL", "MAI", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DEZEMBER"},
  {"JANVIER", "FÉVRIER", "MARS", "AVRIL", "MAI", "JUIN", "JUILLET", "AOÛT", "SEPTEMBRE", "OCTOBRE", "NOVEMBRE", "DÉCEMBRE"},
  {"ENERO", "FEBRERO", "MARZO", "ABRIL", "MAYO", "JUNIO", "JULIO", "AGOSTO", "SEPTIEMBRE", "OCTUBRE", "NOVIEMBRE", "DICIEMBRE"},
  {"GENNAIO", "FEBBRAIO", "MARZO", "APRILE", "MAGGIO", "GIUGNO", "LUGLIO", "AGOSTO", "SETTEMBRE", "OTTOBRE", "NOVEMBRE", "DICEMBRE"},
  {"JANEIRO", "FEVEREIRO", "MARÇO", "ABRIL", "MAIO", "JUNHO", "JULHO", "AGOSTO", "SETEMBRO", "OUTUBRO", "NOVEMBRO", "DEZEMBRO"},
  {"JANUARI", "FEBRUARI", "MAART", "APRIL", "MEI", "JUNI", "JULI", "AUGUSTUS", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"},
  {"STYCZEŃ", "LUTY", "MARZEC", "KWIECIEŃ", "MAJ", "CZERWIEC", "LIPIEC", "SIERPIEŃ", "WRZESIEŃ", "PAŹDZIERNIK", "LISTOPAD", "GRUDZIEŃ"},
  {"JANUARI", "FEBRUARI", "MARS", "APRIL", "MAJ", "JUNI", "JULI", "AUGUSTI", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"},
  {"JANUAR", "FEBRUAR", "MARTS", "APRIL", "MAJ", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"},
  {"JANUAR", "FEBRUAR", "MARS", "APRIL", "MAI", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DESEMBER"},
  {"TAMMIKUU", "HELMIKUU", "MAALISKUU", "HUHTIKUU", "TOUKOKUU", "KESÄKUU", "HEINÄKUU", "ELOKUU", "SYYSKUU", "LOKAKUU", "MARRASKUU", "JOULUKUU"},
};

const char *const kLanguageNames[kLanguageCount] = {
  "English", "Deutsch", "Français", "Español", "Italiano", "Português", "Nederlands", "Polski", "Svenska", "Dansk", "Norsk", "Suomi"
};

const char *const kDstNames[] = {"", "Europe", "USA", "Australia", "New Zealand", "Chile"};

// Polish letters have no Latin-1 code, so they occupy 0x80-0x8F.
int polishByte(int cp) {
  switch (cp) {
    case 0x0105: return 0x80;
    case 0x0107: return 0x81;
    case 0x0119: return 0x82;
    case 0x0142: return 0x83;
    case 0x0144: return 0x84;
    case 0x015B: return 0x85;
    case 0x017A: return 0x86;
    case 0x017C: return 0x87;
    case 0x0104: return 0x88;
    case 0x0106: return 0x89;
    case 0x0118: return 0x8A;
    case 0x0141: return 0x8B;
    case 0x0143: return 0x8C;
    case 0x015A: return 0x8D;
    case 0x0179: return 0x8E;
    case 0x017B: return 0x8F;
    default: return -1;
  }
}

int codepointForByte(unsigned char b) {
  switch (b) {
    case 0x80: return 0x0105;
    case 0x81: return 0x0107;
    case 0x82: return 0x0119;
    case 0x83: return 0x0142;
    case 0x84: return 0x0144;
    case 0x85: return 0x015B;
    case 0x86: return 0x017A;
    case 0x87: return 0x017C;
    case 0x88: return 0x0104;
    case 0x89: return 0x0106;
    case 0x8A: return 0x0118;
    case 0x8B: return 0x0141;
    case 0x8C: return 0x0143;
    case 0x8D: return 0x015A;
    case 0x8E: return 0x0179;
    case 0x8F: return 0x017B;
    default: return b;
  }
}

int decodeUtf8(const char *&p) {
  const unsigned char c = static_cast<unsigned char>(*p);
  if (c == 0) return 0;
  if (c < 0x80) { p++; return c; }
  if ((c & 0xE0) == 0xC0 && p[1]) {
    int cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(p[1]) & 0x3F);
    p += 2; return cp;
  }
  if ((c & 0xF0) == 0xE0 && p[1] && p[2]) {
    int cp = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(p[1]) & 0x3F) << 6) |
             (static_cast<unsigned char>(p[2]) & 0x3F);
    p += 3; return cp;
  }
  p++; return '?';
}

void appendUtf8(String &out, int cp) {
  if (cp < 0x80) { out += static_cast<char>(cp); return; }
  if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
    return;
  }
  out += static_cast<char>(0xE0 | (cp >> 12));
  out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
  out += static_cast<char>(0x80 | (cp & 0x3F));
}

} // namespace

int getLanguageIndex() { return getLanguage(); }

const char *textUtf8(TextId id) {
  int lang = getLanguage();
  if (lang < 0 || lang >= kLanguageCount) lang = 0;
  return kText[lang][static_cast<int>(id)];
}

const char *text(TextId id) { return toDisplay(textUtf8(id)); }

const char *monthName(int monthIndex) {
  if (monthIndex < 0 || monthIndex > 11) monthIndex = 0;
  int lang = getLanguage();
  if (lang < 0 || lang >= kLanguageCount) lang = 0;
  return toDisplay(kMonths[lang][monthIndex]);
}

const char *languageName(int index) {
  if (index < 0 || index >= kLanguageCount) index = 0;
  return toDisplay(kLanguageNames[index]);
}

const char *languageNameUtf8(int index) {
  if (index < 0 || index >= kLanguageCount) index = 0;
  return kLanguageNames[index];
}

const char *dstRuleName(int rule) {
  if (rule <= 0 || rule > 5) return text(TextId::Off);
  return kDstNames[rule];
}

// Lowercase letters for each language, extras immediately after a-z.
// Shift derives the capitals. Digits and symbols never change case.
static const char *const kLetterUtf8[kLanguageCount] = {
  "abcdefghijklmnopqrstuvwxyz",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA0\xC3\xA2\xC3\xA7\xC3\xA8\xC3\xA9\xC3\xAA\xC3\xAB\xC3\xAE\xC3\xAF\xC3\xB4\xC3\xB9\xC3\xBB\xC3\xBF\xC3\xA6",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA1\xC3\xA9\xC3\xAD\xC3\xB1\xC3\xB3\xC3\xBA\xC3\xBC",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA0\xC3\xA8\xC3\xA9\xC3\xAC\xC3\xB2\xC3\xB9",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA0\xC3\xA1\xC3\xA2\xC3\xA3\xC3\xA7\xC3\xA9\xC3\xAA\xC3\xAD\xC3\xB3\xC3\xB4\xC3\xB5\xC3\xBA",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA9\xC3\xAB\xC3\xAF",
  "abcdefghijklmnopqrstuvwxyz\xC4\x85\xC4\x87\xC4\x99\xC5\x82\xC5\x84\xC5\x9B\xC5\xBA\xC5\xBC",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA5\xC3\xA4\xC3\xB6",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA6\xC3\xB8\xC3\xA5",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA6\xC3\xB8\xC3\xA5",
  "abcdefghijklmnopqrstuvwxyz\xC3\xA4\xC3\xB6",
};

static const char kTailUtf8[] = "0123456789 -.'!@#$%&*()+=?/";

static char kLower[96];
static char kUpper[96];
static int kLetterCount = 0;
static int kKeyCount = 0;
static int kBuiltFor = -1;

// ß and ÿ stay themselves: the font has no capital form for either.
unsigned char shiftedByte(unsigned char b) {
  if (b >= 'a' && b <= 'z') return static_cast<unsigned char>(b - 32);
  if (b >= 0x80 && b <= 0x87) return static_cast<unsigned char>(b + 8);
  switch (b) {
    case 0xE0: return 0xC0;
    case 0xE1: return 0xC1;
    case 0xE2: return 0xC2;
    case 0xE3: return 0xC3;
    case 0xE4: return 0xC4;
    case 0xE5: return 0xC5;
    case 0xE6: return 0xC6;
    case 0xE7: return 0xC7;
    case 0xE8: return 0xC8;
    case 0xE9: return 0xC9;
    case 0xEA: return 0xCA;
    case 0xEB: return 0xCB;
    case 0xEC: return 0xCC;
    case 0xED: return 0xCD;
    case 0xEE: return 0xCE;
    case 0xEF: return 0xCF;
    case 0xF1: return 0xD1;
    case 0xF2: return 0xD2;
    case 0xF3: return 0xD3;
    case 0xF4: return 0xD4;
    case 0xF5: return 0xD5;
    case 0xF6: return 0xD6;
    case 0xF8: return 0xD8;
    case 0xF9: return 0xD9;
    case 0xFA: return 0xDA;
    case 0xFB: return 0xDB;
    case 0xFC: return 0xDC;
    default: return b;
  }
}

void appendDisplay(char *dest, int &n, int cap, const char *utf8) {
  const char *p = utf8 ? utf8 : "";
  while (*p && n < cap - 1) {
    int cp = decodeUtf8(p);
    int mapped = cp < 256 ? cp : polishByte(cp);
    dest[n++] = mapped < 0 ? '?' : static_cast<char>(mapped);
  }
}

void ensureKeyboard() {
  int lang = getLanguage();
  if (lang < 0 || lang >= kLanguageCount) lang = 0;
  if (kBuiltFor == lang) return;
  kLetterCount = 0;
  kKeyCount = 0;
  appendDisplay(kLower, kKeyCount, (int)sizeof(kLower), kLetterUtf8[lang]);
  kLetterCount = kKeyCount;
  appendDisplay(kLower, kKeyCount, (int)sizeof(kLower), kTailUtf8);
  kLower[kKeyCount] = '\0';
  for (int i = 0; i < kKeyCount; i++) {
    unsigned char b = static_cast<unsigned char>(kLower[i]);
    kUpper[i] = static_cast<char>(i < kLetterCount ? shiftedByte(b) : b);
  }
  kUpper[kKeyCount] = '\0';
  kBuiltFor = lang;
}

void rebuildKeyboard() { kBuiltFor = -1; }

const char *keyboardChars(bool upper) {
  ensureKeyboard();
  return upper ? kUpper : kLower;
}

int keyboardCharCount() {
  ensureKeyboard();
  return kKeyCount;
}

int keyboardLetterCount() {
  ensureKeyboard();
  return kLetterCount;
}

const char *toDisplay(const char *utf8) {
  static char bufs[8][96];
  static int slot = 0;
  char *out = bufs[slot++ & 7];
  int n = 0;
  const char *p = utf8 ? utf8 : "";
  while (*p && n < 94) {
    int cp = decodeUtf8(p);
    int mapped = cp < 256 ? cp : polishByte(cp);
    out[n++] = mapped < 0 ? '?' : static_cast<char>(mapped);
  }
  out[n] = '\0';
  return out;
}

String fromDisplay(const char *displayBytes) {
  String out;
  if (!displayBytes) return out;
  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(displayBytes); *p; ++p) {
    appendUtf8(out, codepointForByte(*p));
  }
  return out;
}
