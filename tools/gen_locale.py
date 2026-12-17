# Generates src/UiText.cpp from UTF-8 tables.
# One-shot helper; the generated file is what the firmware compiles.

ROWS = [
    # EN
    ["Settings", "Light", "Time", "Weather", "WiFi", "System",
     "Nightlight", "Frontlight", "Front mode", "Timezone", "DST rule", "12/24",
     "On", "Off", "Auto", "Manual", "City", "Setup", "Reset", "Language", "Units", "Invert colors",
     "Via smartphone", "On this clock", "Yes", "No", "Delete", "Done",
     "Network", "Password", "Place", "Waiting", "Connected", "Failed", "Connecting",
     "No networks", "Press and hold to go back", "Shift", "Update", "Update (OTA)", "Install", "Reinstall", "Up to date", "Update via phone", "No release", "No file", "Network", "HTTPS only", "Busy", "Too large", "Write failed", "Wrong file", "Currently installed", "new", "Scan the code", "Red", "Green", "Blue", "Color", "Factory reset"],
    # DE
    ["Einstellungen", "Licht", "Zeit", "Wetter", "WLAN", "System",
     "Nachtlicht", "Frontlicht", "Lichtmodus", "Zeitzone", "Sommerzeit Regel", "12/24",
     "An", "Aus", "Auto", "Manuell", "Ort", "Einrichten", "Reset", "Sprache", "Einheit", "Farben invertieren",
     "Über Smartphone", "Über diese Uhr", "Ja", "Nein", "Löschen", "Fertig",
     "Netzwerk", "Passwort", "Ort", "Warten", "Verbunden", "Fehlgeschlagen", "Verbinde",
     "Kein Netz", "Gedrückt halten führt zurück", "Groß", "Update", "Update (OTA)", "Installieren", "Neu installieren", "Aktuell", "Update über Smartphone", "Keine Veröffentlichung", "Keine Datei", "Netzwerk", "Nur HTTPS", "Belegt", "Zu groß", "Schreibfehler", "Falsche Datei", "Aktuell installiert", "neu", "Code scannen", "Rot", "Grün", "Blau", "Farbe", "Werkseinstellungen"],
    # FR
    ["Réglages", "Lumière", "Heure", "Météo", "WiFi", "Système",
     "Veilleuse", "Éclairage", "Mode lumière", "Fuseau", "Règle d'été", "12/24",
     "Marche", "Arrêt", "Auto", "Manuel", "Ville", "Régler", "Reset", "Langue", "Unités", "Inverser les couleurs",
     "Par smartphone", "Sur cette horloge", "Oui", "Non", "Effacer", "OK",
     "Réseau", "Mot de passe", "Lieu", "Attente", "Connecté", "Échec", "Connexion",
     "Aucun réseau", "Maintenir pour revenir", "Maj", "Mise à jour", "Mise à jour (OTA)", "Installer", "Réinstaller", "À jour", "Mise à jour par téléphone", "Aucune version", "Aucun fichier", "Réseau", "HTTPS seulement", "Occupé", "Trop gros", "Écriture", "Mauvais fichier", "Version installée", "nouveau", "Scannez le code", "Rouge", "Vert", "Bleu", "Couleur", "Réglages d'usine"],
    # ES
    ["Ajustes", "Luz", "Hora", "Tiempo", "WiFi", "Sistema",
     "Luz noche", "Frontal", "Modo luz", "Zona", "Regla de verano", "12/24",
     "Activo", "Apagado", "Auto", "Manual", "Ciudad", "Ajuste", "Reset", "Idioma", "Unidades", "Invertir colores",
     "Por smartphone", "En este reloj", "Sí", "No", "Borrar", "Listo",
     "Red", "Clave", "Lugar", "Espera", "Conectado", "Fallo", "Conectando",
     "Sin redes", "Mantén pulsado para volver", "Mayús", "Actualizar", "Actualizar (OTA)", "Instalar", "Reinstalar", "Al día", "Actualizar con el móvil", "Sin versión", "Sin archivo", "Red", "Solo HTTPS", "Ocupado", "Demasiado grande", "Error al escribir", "Archivo incorrecto", "Instalada ahora", "nueva", "Escanea el código", "Rojo", "Verde", "Azul", "Color", "Ajustes de fábrica"],
    # IT
    ["Impostazioni", "Luce", "Ora", "Meteo", "WiFi", "Sistema",
     "Notte", "Frontale", "Modo luce", "Fuso", "Regola estate", "12/24",
     "Acceso", "Spento", "Auto", "Manuale", "Città", "Regola", "Reset", "Lingua", "Unità", "Inverti colori",
     "Da smartphone", "Su questo orologio", "Sì", "No", "Cancella", "OK",
     "Rete", "Password", "Luogo", "Attesa", "Connesso", "Errore", "Connetto",
     "Nessuna rete", "Tieni premuto per tornare", "Maiusc", "Aggiorna", "Aggiorna (OTA)", "Installa", "Reinstalla", "Aggiornato", "Aggiorna da telefono", "Nessuna versione", "Nessun file", "Rete", "Solo HTTPS", "Occupato", "Troppo grande", "Scrittura", "File errato", "Installata ora", "nuova", "Scansiona il codice", "Rosso", "Verde", "Blu", "Colore", "Valori di fabbrica"],
    # PT
    ["Definições", "Luz", "Hora", "Tempo", "WiFi", "Sistema",
     "Luz noite", "Frontal", "Modo luz", "Fuso", "Regra de verão", "12/24",
     "Ligado", "Desligado", "Auto", "Manual", "Cidade", "Ajuste", "Reset", "Idioma", "Unidades", "Inverter cores",
     "Pelo smartphone", "Neste relógio", "Sim", "Não", "Apagar", "OK",
     "Rede", "Senha", "Local", "Espera", "Ligado", "Falhou", "A ligar",
     "Sem redes", "Mantém premido para voltar", "Maiús", "Atualizar", "Atualizar (OTA)", "Instalar", "Reinstalar", "Atual", "Atualizar pelo telemóvel", "Sem versão", "Sem ficheiro", "Rede", "Só HTTPS", "Ocupado", "Demasiado grande", "Erro ao gravar", "Ficheiro errado", "Instalada agora", "nova", "Lê o código", "Vermelho", "Verde", "Azul", "Cor", "Definições de fábrica"],
    # NL
    ["Instellingen", "Licht", "Tijd", "Weer", "WiFi", "Systeem",
     "Nachtlamp", "Voorlicht", "Lichtmodus", "Tijdzone", "Zomertijdregel", "12/24",
     "Aan", "Uit", "Auto", "Handmatig", "Plaats", "Instellen", "Reset", "Taal", "Eenheid", "Kleuren omkeren",
     "Via smartphone", "Op deze klok", "Ja", "Nee", "Wissen", "Klaar",
     "Netwerk", "Wachtwoord", "Plaats", "Wachten", "Verbonden", "Mislukt", "Verbinden",
     "Geen netwerk", "Ingedrukt houden om terug te gaan", "Hoofd", "Bijwerken", "Bijwerken (OTA)", "Installeren", "Opnieuw", "Actueel", "Bijwerken via telefoon", "Geen versie", "Geen bestand", "Netwerk", "Alleen HTTPS", "Bezet", "Te groot", "Schrijffout", "Verkeerd bestand", "Nu geïnstalleerd", "nieuw", "Scan de code", "Rood", "Groen", "Blauw", "Kleur", "Fabrieksinstellingen"],
    # PL
    ["Ustawienia", "Światło", "Czas", "Pogoda", "WiFi", "System",
     "Nocne", "Oświetlenie", "Tryb światła", "Strefa", "Reguła letnia", "12/24",
     "Wł.", "Wył.", "Auto", "Ręczny", "Miasto", "Ustaw", "Reset", "Język", "Jednostki", "Odwróć kolory",
     "Przez smartfon", "Na tym zegarze", "Tak", "Nie", "Usuń", "Gotowe",
     "Sieć", "Hasło", "Miejsce", "Czekam", "Połączono", "Błąd", "Łączę",
     "Brak sieci", "Przytrzymaj, aby wrócić", "Duże", "Aktualizuj", "Aktualizuj (OTA)", "Instaluj", "Ponownie", "Aktualny", "Aktualizuj telefonem", "Brak wersji", "Brak pliku", "Sieć", "Tylko HTTPS", "Zajęte", "Za duży", "Błąd zapisu", "Zły plik", "Teraz zainstalowana", "nowa", "Skanuj kod", "Czerwony", "Zielony", "Niebieski", "Kolor", "Ustawienia fabryczne"],
    # SV
    ["Inställningar", "Ljus", "Tid", "Väder", "WiFi", "System",
     "Nattlampa", "Frontljus", "Ljusläge", "Tidszon", "Sommartidsregel", "12/24",
     "På", "Av", "Auto", "Manuell", "Ort", "Inställning", "Reset", "Språk", "Enhet", "Invertera färger",
     "Via smartphone", "På den här klockan", "Ja", "Nej", "Radera", "Klar",
     "Nätverk", "Lösenord", "Plats", "Väntar", "Ansluten", "Misslyckades", "Ansluter",
     "Inget nät", "Håll intryckt för att gå tillbaka", "Vers", "Uppdatera", "Uppdatera (OTA)", "Installera", "Ominstallera", "Aktuell", "Uppdatera via telefon", "Ingen version", "Ingen fil", "Nätverk", "Bara HTTPS", "Upptagen", "För stor", "Skrivfel", "Fel fil", "Installerad nu", "ny", "Skanna koden", "Röd", "Grön", "Blå", "Färg", "Fabriksinställningar"],
    # DA
    ["Indstillinger", "Lys", "Tid", "Vejr", "WiFi", "System",
     "Natlys", "Frontlys", "Lysfunktion", "Tidszone", "Sommertidsregel", "12/24",
     "Til", "Fra", "Auto", "Manuel", "By", "Opsætning", "Reset", "Sprog", "Enhed", "Invertér farver",
     "Via smartphone", "På dette ur", "Ja", "Nej", "Slet", "Færdig",
     "Netværk", "Adgangskode", "Sted", "Venter", "Forbundet", "Fejlede", "Forbinder",
     "Intet net", "Hold inde for at gå tilbage", "Store", "Opdater", "Opdater (OTA)", "Installer", "Geninstaller", "Aktuel", "Opdater via telefon", "Ingen version", "Ingen fil", "Netværk", "Kun HTTPS", "Optaget", "For stor", "Skrivefejl", "Forkert fil", "Installeret nu", "ny", "Scan koden", "Rød", "Grøn", "Blå", "Farve", "Fabriksindstillinger"],
    # NO
    ["Innstillinger", "Lys", "Tid", "Vær", "WiFi", "System",
     "Nattlys", "Frontlys", "Lysmodus", "Tidssone", "Sommertidsregel", "12/24",
     "På", "Av", "Auto", "Manuell", "Sted", "Oppsett", "Reset", "Språk", "Enhet", "Inverter farger",
     "Via smarttelefon", "På denne klokken", "Ja", "Nei", "Slett", "Ferdig",
     "Nettverk", "Passord", "Sted", "Venter", "Tilkoblet", "Feilet", "Kobler til",
     "Ingen nett", "Hold inne for å gå tilbake", "Store", "Oppdater", "Oppdater (OTA)", "Installer", "På nytt", "Oppdatert", "Oppdater via telefon", "Ingen versjon", "Ingen fil", "Nettverk", "Bare HTTPS", "Opptatt", "For stor", "Skrivefeil", "Feil fil", "Installert nå", "ny", "Skann koden", "Rød", "Grønn", "Blå", "Farge", "Fabrikkinnstillinger"],
    # FI
    ["Asetukset", "Valo", "Aika", "Sää", "WiFi", "Järjestelmä",
     "Yövalo", "Etovalo", "Valotila", "Aikavyöhyke", "Kesäaikasääntö", "12/24",
     "Päällä", "Pois", "Auto", "Käsi", "Paikka", "Asetus", "Reset", "Kieli", "Yksikkö", "Käännä värit",
     "Puhelimella", "Tällä kellolla", "Kyllä", "Ei", "Poista", "Valmis",
     "Verkko", "Salasana", "Paikka", "Odottaa", "Yhdistetty", "Epäonnistui", "Yhdistää",
     "Ei verkkoja", "Pidä painettuna palataksesi", "Isot", "Päivitä", "Päivitä (OTA)", "Asenna", "Uudelleen", "Ajantasalla", "Päivitä puhelimella", "Ei versiota", "Ei tiedostoa", "Verkko", "Vain HTTPS", "Varattu", "Liian suuri", "Kirjoitusvirhe", "Väärä tiedosto", "Asennettu nyt", "uusi", "Skannaa koodi", "Punainen", "Vihreä", "Sininen", "Väri", "Tehdasasetukset"],
]

MONTHS = [
    ["JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"],
    ["JANUAR", "FEBRUAR", "MÄRZ", "APRIL", "MAI", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DEZEMBER"],
    ["JANVIER", "FÉVRIER", "MARS", "AVRIL", "MAI", "JUIN", "JUILLET", "AOÛT", "SEPTEMBRE", "OCTOBRE", "NOVEMBRE", "DÉCEMBRE"],
    ["ENERO", "FEBRERO", "MARZO", "ABRIL", "MAYO", "JUNIO", "JULIO", "AGOSTO", "SEPTIEMBRE", "OCTUBRE", "NOVIEMBRE", "DICIEMBRE"],
    ["GENNAIO", "FEBBRAIO", "MARZO", "APRILE", "MAGGIO", "GIUGNO", "LUGLIO", "AGOSTO", "SETTEMBRE", "OTTOBRE", "NOVEMBRE", "DICEMBRE"],
    ["JANEIRO", "FEVEREIRO", "MARÇO", "ABRIL", "MAIO", "JUNHO", "JULHO", "AGOSTO", "SETEMBRO", "OUTUBRO", "NOVEMBRO", "DEZEMBRO"],
    ["JANUARI", "FEBRUARI", "MAART", "APRIL", "MEI", "JUNI", "JULI", "AUGUSTUS", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"],
    ["STYCZEŃ", "LUTY", "MARZEC", "KWIECIEŃ", "MAJ", "CZERWIEC", "LIPIEC", "SIERPIEŃ", "WRZESIEŃ", "PAŹDZIERNIK", "LISTOPAD", "GRUDZIEŃ"],
    ["JANUARI", "FEBRUARI", "MARS", "APRIL", "MAJ", "JUNI", "JULI", "AUGUSTI", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"],
    ["JANUAR", "FEBRUAR", "MARTS", "APRIL", "MAJ", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DECEMBER"],
    ["JANUAR", "FEBRUAR", "MARS", "APRIL", "MAI", "JUNI", "JULI", "AUGUST", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DESEMBER"],
    ["TAMMIKUU", "HELMIKUU", "MAALISKUU", "HUHTIKUU", "TOUKOKUU", "KESÄKUU", "HEINÄKUU", "ELOKUU", "SYYSKUU", "LOKAKUU", "MARRASKUU", "JOULUKUU"],
]

NAMES = ["English", "Deutsch", "Français", "Español", "Italiano", "Português",
         "Nederlands", "Polski", "Svenska", "Dansk", "Norsk", "Suomi"]

KEYS = (" -.'0123456789"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "!@#$%&*()+=?/"
        "äöüÄÖÜßàáâãåæçèéêëìíîïñòóôõøùúûýÿ"
        "ąćęłńśźżĄĆĘŁŃŚŹŻ")

assert all(len(r) == 60 for r in ROWS)
assert all(len(m) == 12 for m in MONTHS)

def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'

out = []
out.append('#include "UiText.h"')
out.append("")
out.append('#include "SettingsMenu.h"')
out.append("")
out.append("namespace {")
out.append("")
out.append("const char *const kText[kLanguageCount][static_cast<int>(TextId::Count)] = {")
for row in ROWS:
    out.append("  {" + ", ".join(cstr(s) for s in row) + "},")
out.append("};")
out.append("")
out.append("const char *const kMonths[kLanguageCount][12] = {")
for row in MONTHS:
    out.append("  {" + ", ".join(cstr(s) for s in row) + "},")
out.append("};")
out.append("")
out.append("const char *const kLanguageNames[kLanguageCount] = {")
out.append("  " + ", ".join(cstr(s) for s in NAMES))
out.append("};")
out.append("")
out.append("const char *const kDstNames[] = {\"\", \"Europe\", \"USA\", \"Australia\", \"New Zealand\", \"Chile\"};")
out.append("")
out.append("// Polish letters have no Latin-1 code, so they occupy 0x80-0x8F.")
out.append("int polishByte(int cp) {")
out.append("  switch (cp) {")
pairs = [
    (0x0105, 0x80), (0x0107, 0x81), (0x0119, 0x82), (0x0142, 0x83),
    (0x0144, 0x84), (0x015B, 0x85), (0x017A, 0x86), (0x017C, 0x87),
    (0x0104, 0x88), (0x0106, 0x89), (0x0118, 0x8A), (0x0141, 0x8B),
    (0x0143, 0x8C), (0x015A, 0x8D), (0x0179, 0x8E), (0x017B, 0x8F),
]
for cp, b in pairs:
    out.append("    case 0x%04X: return 0x%02X;" % (cp, b))
out.append("    default: return -1;")
out.append("  }")
out.append("}")
out.append("")
out.append("int codepointForByte(unsigned char b) {")
out.append("  switch (b) {")
for cp, b in pairs:
    out.append("    case 0x%02X: return 0x%04X;" % (b, cp))
out.append("    default: return b;")
out.append("  }")
out.append("}")
out.append("")
out.append("int decodeUtf8(const char *&p) {")
out.append("  const unsigned char c = static_cast<unsigned char>(*p);")
out.append("  if (c == 0) return 0;")
out.append("  if (c < 0x80) { p++; return c; }")
out.append("  if ((c & 0xE0) == 0xC0 && p[1]) {")
out.append("    int cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(p[1]) & 0x3F);")
out.append("    p += 2; return cp;")
out.append("  }")
out.append("  if ((c & 0xF0) == 0xE0 && p[1] && p[2]) {")
out.append("    int cp = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(p[1]) & 0x3F) << 6) |")
out.append("             (static_cast<unsigned char>(p[2]) & 0x3F);")
out.append("    p += 3; return cp;")
out.append("  }")
out.append("  p++; return '?';")
out.append("}")
out.append("")
out.append("void appendUtf8(String &out, int cp) {")
out.append("  if (cp < 0x80) { out += static_cast<char>(cp); return; }")
out.append("  if (cp < 0x800) {")
out.append("    out += static_cast<char>(0xC0 | (cp >> 6));")
out.append("    out += static_cast<char>(0x80 | (cp & 0x3F));")
out.append("    return;")
out.append("  }")
out.append("  out += static_cast<char>(0xE0 | (cp >> 12));")
out.append("  out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));")
out.append("  out += static_cast<char>(0x80 | (cp & 0x3F));")
out.append("}")
out.append("")
out.append("} // namespace")
out.append("")
out.append("int getLanguageIndex() { return getLanguage(); }")
out.append("")
out.append("const char *textUtf8(TextId id) {")
out.append("  int lang = getLanguage();")
out.append("  if (lang < 0 || lang >= kLanguageCount) lang = 0;")
out.append("  return kText[lang][static_cast<int>(id)];")
out.append("}")
out.append("")
out.append("const char *text(TextId id) { return toDisplay(textUtf8(id)); }")
out.append("")
out.append("const char *monthName(int monthIndex) {")
out.append("  if (monthIndex < 0 || monthIndex > 11) monthIndex = 0;")
out.append("  int lang = getLanguage();")
out.append("  if (lang < 0 || lang >= kLanguageCount) lang = 0;")
out.append("  return toDisplay(kMonths[lang][monthIndex]);")
out.append("}")
out.append("")
out.append("const char *languageName(int index) {")
out.append("  if (index < 0 || index >= kLanguageCount) index = 0;")
out.append("  return toDisplay(kLanguageNames[index]);")
out.append("}")
out.append("")
out.append("const char *dstRuleName(int rule) {")
out.append("  if (rule <= 0 || rule > 5) return text(TextId::Off);")
out.append("  return kDstNames[rule];")
out.append("}")
out.append("")
out.append("static const char kKeyboardUtf8[] = %s;" % cstr(KEYS))
out.append("const char *keyboardChars() { return kKeyboardUtf8; }")
out.append("int keyboardCharCount() { return static_cast<int>(sizeof(kKeyboardUtf8) - 1); }")
out.append("")
out.append("const char *toDisplay(const char *utf8) {")
out.append("  static char bufs[8][96];")
out.append("  static int slot = 0;")
out.append("  char *out = bufs[slot++ & 7];")
out.append("  int n = 0;")
out.append("  const char *p = utf8 ? utf8 : \"\";")
out.append("  while (*p && n < 94) {")
out.append("    int cp = decodeUtf8(p);")
out.append("    int mapped = cp < 256 ? cp : polishByte(cp);")
out.append("    out[n++] = mapped < 0 ? '?' : static_cast<char>(mapped);")
out.append("  }")
out.append("  out[n] = '\\0';")
out.append("  return out;")
out.append("}")
out.append("")
out.append("String fromDisplay(const char *displayBytes) {")
out.append("  String out;")
out.append("  if (!displayBytes) return out;")
out.append("  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(displayBytes); *p; ++p) {")
out.append("    appendUtf8(out, codepointForByte(*p));")
out.append("  }")
out.append("  return out;")
out.append("}")
out.append("")

# The per-language keyboard in src/UiText.cpp is maintained by hand.
# Regenerating the file from here would drop Shift's case map.
raise SystemExit("Edit src/UiText.cpp directly. This generator does not emit the keyboard.")

path = r"c:\Users\domin\Desktop\paperwake\src\UiText.cpp"
open(path, "w", encoding="utf-8", newline="\n").write("\n".join(out))
print("wrote", path, "langs", len(ROWS))
