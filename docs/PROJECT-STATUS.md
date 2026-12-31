# Emperor Spice: Projektstand

Stand: 04.12.2026 · Repo: https://github.com/badrig217/EmperorSpice · Aktuelles Release: **v1.1** (7.11.2026)

## Worum es geht

Emperor Spice macht „Emperor: Schlacht um Dune“ (2001, Westwood/EA) auf modernen Windows-PCs spielbar und modernisiert es nach und nach, auf Deutsch und Englisch. Es baut auf [Emperor Reborn](https://github.com/azmawee/EmperorReborn) (azmawee), das wiederum auf [EmperorLauncher](https://github.com/wheybags/EmperorLauncher) (wheybags) aufbaut. Seit dem 04.12.2026 ist es ein eigenständiges Repo (auf GitHub vom Fork gelöst), Reborn bleibt in der README als Grundlage genannt. Im Repo und im Release stecken **keine Spieldateien**. Alles kommt von den CDs bzw. ISOs des Spielers und dessen Patch 1.09.

Das Ziel des Projektinhabers: ein „Remaster durch Modernisieren“. Die Original-Engine bleibt, und alles, was man sieht und anfasst, wird Schritt für Schritt erneuert. Eine komplett neue Engine (wie CorrinoEngine) wurde bewusst ausgeschlossen.

## Fertig

| Version | Inhalt |
|---|---|
| v1.0 | Fork, deutsch/englischer Launcher mit moderner DPI-fester Oberfläche, Installer von CDs **oder ISO-Dateien** (eigener ISO9660/Joliet-Leser, Disc-Erkennung über Inhalt, Ordner-Scan), Patch 1.09 DE/EN wird automatisch angewendet, Grafik-Paket (dgVoodoo2 + ReShade mit SMAA, Curves, Vibrance, LumaSharpen) wird beim Build geladen und per SHA256 geprüft, Desktop-Verknüpfung, Geld-Cheat (Strg+Umschalt+M = +25.000, nur Einzelspieler), neue README und INSTALL.txt, Aufräumen der Altlasten |
| v1.1 | Kamera-Zoom (Original/1,25/1,5/1,75), große Meldungen im Spiel (SmallHD 2x aus DejaVu Sans, ab 1440p automatisch an), Absicherung des Multiplayers (aus dem technischen Review), Versionsnummer 1.1 |

Alles davon hat der Projektinhaber auf Windows 11, deutsche Version, 2560×1440, AMD RX 7800 XT getestet. Die einzige Ausnahme ist der Multiplayer, dafür steht ein Test mit zwei Rechnern noch aus.

## Offen

### Übergabe (03.12.): so geht es weiter
Gearbeitet wird ab jetzt in **Claude Code, eine Sitzung pro Thema**. Diese Datei, `CLAUDE.md`, `docs/reverse-engineering.md` und `docs/re/` sind das Gedächtnis: Am Ende jeder Sitzung hier den Stand nachtragen.

**PR #14** (Branch `stau-melder`, CI grün, konfliktfrei mit main, **nicht gemergt**) enthält alles vom 15.11.: Stau-Melder, Gruppenbewegung, Info-Texte im Spiel, Radar-Beruhigung, Multiplayer-Übersicht im Launcher, Sync-Check und Befehlsprotokoll im Debug-Log, Code-Review-Fixes, Symbol-Landkarte, CI auf Node 24. PR #12 (Grafik-Werkstatt) und #13 (Launcher-Umbau) sind gemergt. Letztes Release: v1.1.

**Tests des Projektinhabers (stehen alle aus):**
1. **Gruppen in Formation:** Stand und Bedienung siehe „Neu gebaut (28.12.)“ weiter unten. `emperor.txt` schicken: Zeilen „Gruppe #…“ (Ankunftszeiten, Streuung).
2. **Stau-Melder** (Debug-Log): Zeilen „Stau: …“, „Stau-Lage“. Bekannte Lücke: Kriechen/Pendeln im Pulk wird nicht erkannt (Verbesserung „kommt dem Ziel kaum näher“ besprochen, nicht gebaut).
3. **Radar-Beruhigung:** an derselben Klippe mit und ohne Haken „Ruhigeres Radar“ vergleichen. Optional Bestätigung der Ursache: `FogRegrowRate` per Mod hochsetzen.
4. **Info-Texte:** Strg+Umschalt+L (Marke), Strg+Umschalt+M (Geld-Cheat), J (Formation an/aus).
5. **Launcher:** neue Haken (Gruppenbewegung, Ruhigeres Radar), Mehrspieler-Reiter „Muss bei allen Spielern gleich sein“ (Layout nur übersetzt, nicht angesehen), HD-Texturen neu erzeugen (Rezept v6, Farben), Hell/Dunkel.
6. **Multiplayer mit zwei Rechnern:** beide Debug-Log an, gleiche Einstellungen, Gruppen losschicken; beide `emperor.txt` vergleichen („Sync Tick …“ muss gleich sein). Auch: deutsche gegen englische Game.exe.

**Danach (Reihenfolge-Vorschlag):**
- Release **v1.2** vorbereiten: `kLauncherVersion` + package.ps1, Release-Text, Debug-Log-Standard für den Release festlegen (Empfehlung: aus), PR #14 mergen.
- Gruppenbewegung nach Test nachjustieren (Untergrenze 50 % Tempo, Formationsgröße); dann **Taktikband** (Schritt 2).
- Stau-Melder: Kriechen/Pendeln erkennen.
- Multiplayer: Einstellungsabgleich vor Spielstart; später Matchmaking (Webspace-Liste, VPS für Lobby/Weiterleitung).
- Grundverständnis Teil 2: „Entdecker-Modus“ (Einheit ins Log, Funktions-Spur).
- ~~Emperor Reborn vergleichen~~ **erledigt (04.12.):** Reborn v2.1–v2.5 (Breitbild-Fixes, 4:3-Filme, Upscale-Modi) erschienen vor der Abspaltung (30.06.) und sind schon drin. Seitdem hat Reborn nur die README geändert. Offene fremde PRs dort: Wine-Fix (haben wir, PR #7), CD-Prüfung (siehe Bekannte Punkte), Rest unnötig. Ein versehentlich bei Reborn geöffneter PR von uns (dort #14, 14.11.) ist geschlossen.
- **Videos in HD, alle 74 (28.12.):** Launcher (`MovieWorkshop.cpp`) sucht die Videos in `data\DATA\MOVIES` und in `disks\EMPEROR2..4` (lose und `MOVIES0001.RFD`), rechnet sie mit zwei KI-Modellen hoch und schreibt H.264 mit Media Foundation nach `data\hdmovies\<Größe>_<Bilder>.mp4` (1280×960). Eine Datei pro Video, deshalb jederzeit unterbrechbar: Fertige bleiben, „Fortsetzen“ macht die fehlenden. Der PC schläft dabei nicht ein; ein fehlerhaftes Video wird einmal wiederholt und dann übersprungen, nach drei Fehlern in Folge ist Schluss. Spiel (`HdMovie.cpp`): Bink läuft weiter, nur das Bild wird ersetzt; fehlt etwas, kommt das Original. Kein Filmkorn (Wunsch des Projektinhabers, Platz sparen). **Zwei Modelle:** x4plus rechnet das halbierte Bild (scharf, erfindet aber), `emperorspice-general-x2` das volle (treu, weicher); wo beide sich widersprechen, gewinnt das treue (`MovieBlend.hpp`). Dieses Modell ist aus realesr-general-x4v3 umgewandelt (`tools/hdmovie-model`). Spieltest 28.12. mit dem Startvideo: „Gesichter und Augen sind besser. Super!“, 11,8 Min. und 17 MB, hochgerechnet 10,6 Std. und 0,9 GB für alle. Verworfen: x4plus mit 0,75 (2,25-mal so langsam, Augen teils trotzdem falsch), Gesichts-KIs (erfinden Gesichtszüge). Harte Linien in der Hologramm-Szene sind mit zwei Modellen weg (an einem Bild geprüft). Wer das Rezept ändert, muss die alten HD-Videos verwerfen, der Dateiname verrät es nicht. **Offen:** Spieltest mit allen Videos, vor allem die aus den Archiven und der Abspann (1 Bild pro Sekunde); Flimmern. Tests: `tools/hdmovie-test` (läuft in der CI).
- Glattere Infanterie (Normalen-Format entschlüsselt, XBF-Schreiber fehlt), Videos in HD, Seitenleiste in HD.
- Spielstände `Test.igs`, `Test2.igs`, `Test3.igs` (Stau-Situationen) liegen beim Projektinhaber.


## Ziel: „Emperor Spice Remaster“ (Vision des Projektinhabers, 14.11.)
Vorbild: **Mass Effect Legendary Edition**. Die alte Engine bleibt, drumherum wird alles modernisiert, damit sich das Spiel 2026 zeitgemäß anfühlt.
- Fertig: moderne Auflösungen, Breitbild, Schrift, Kamera-Zoom; Grafikstil HD (Kantenglättung, Licht, Farben); Stabilität, Multiplayer, Wine, Mods.
- In Arbeit: **Grafik-Werkstatt** im Launcher (Icons, Texturen, Boden per KI + Remaster, beim Spieler lokal, als Mod eingebunden, mit Fortschrittsanzeige). Gebaut, Spieltest steht aus (siehe unten).
- Später: Seitenleiste/Oberfläche neu in HD; **Videos** in HD (Bink 640×480 → KI-Video, eigene Wiedergabe über den Film-Hook; erst Test mit einer kurzen `.bik`); Bugfixes des Originals; Komfort (Steuerung, Speicherstände, Auflösung automatisch).
- Grenzen: 3D-Modelle und Animationen bleiben von 2001; keine modernen Materialien (Normal Maps) in der Engine, der moderne Look wird in die Texturen gebacken.

### Pull Requests / Branches
- PR #12, #13 gemergt; **PR #14 offen** (siehe Übergabe oben). Lokale Branches `hd-workshop`, `launcher-redesign` können gelöscht werden.
- PR #7 (Wine/Proton), #8 (Projektstand) und #9 (Mod-Ordner) sind gemergt, aber noch in keinem Release. Wine ist ungetestet.
- Lokale Branches (`large-font`, `camera-zoom`, `mp-hardening`, `release-1.1`, `cleanup`, `german-support`) sind gemergt und können gelöscht werden.

### Grafikstil „HD“ (PR #10, im Spiel getestet: passt)
- Launcher: „Grafikstil“ Original / Modern / HD (ersetzt den Haken „Grafik-Paket“). Registry: `GraphicsPack`, `GraphicsStyle` (0 = Modern, 1 = HD). Der Launcher setzt beim Start in den Kopien im Spielordner nur `dgVoodoo.conf [DirectX] Resolution` (2x/unforced), bei HD `[GeneralExt] Resampling = lanczos-3` und `ReShade.ini [GENERAL] PresetPath` (`Emperor_HD.ini`/`Emperor_Modern.ini`).
- Preset `graphics/Emperor_HD.ini`: Glamarye Fast Effects (MIT, rj200 @ 9dd9b82, von `fetch-graphics.ps1` geladen) mit Umgebungsverdeckung und Fake-GI, eigener Bloom (`graphics/reshade-shaders/Shaders/EmperorSpice/EmperorBloom.fx`), Curves, Vibrance, AMD CAS.
- Tiefe: Mit DisplayDepth „Normal map“ geprüft. Richtig ist **FAR_PLANE 1.5, nicht umgedreht** (Standard 1000 machte alles flach). Steht im Preset.
- Schwarzes Hauptmenü mit Glamarye (das Menü ist eine 3D-Szene): `EmperorHooks/ReShadeAddon.cpp` meldet sich über die offizielle Add-on-API bei ReShade an (Header v6.8.0 in `EmperorHooks/reshade/`) und schaltet Techniken, die mit „Glamarye“ beginnen, außerhalb einer Mission aus (Missions-Flag `0x817c0c`). Die Anmeldung am echten ReShade 6.8.0 ist unter Wine geprüft. Der Laufzeittest ging unter Wine nicht (D3D11 hängt dort), also im Spiel prüfen. Log-Zeilen: „ReShade add-on: …“.
- **Test im Spiel (13.11.):** Menü-Umschaltung läuft. Glamarye mit richtiger Tiefe ist aber unbrauchbar: Fake GI färbt alles grün, und auch mit `gi_strength=0` gibt es dunkle Schleier an Kartenrand/Seitenleiste und treppige schwarze Kanten am Schleier/Fog. Ohne Glamarye ist alles okay. Deshalb ist Glamarye im HD-Preset **aus** (liegt bei, `gi_strength=0`). HD = Supersampling + Bloom + Curves + Vibrance + CAS.
- Achtung: ReShade schaltet Add-ons ab, sobald es Netzwerkverkehr sieht (Multiplayer). Dann gibt es auch keine Tiefe, Glamarye bleibt wirkungslos.

### Community-Tools gesichtet (13.11.)
Siehe `docs/tools-and-formats.md`: BAG-Format (Musik/Sprache) komplett, Pflichtdateien einer Karte, `rules.txt`. Offen: ob das Spiel lose Dateien in `Data\<PREFIX>\` lädt (der Visual Mod Creator nutzt `Data\Model\rules.txt`). Die Tools selbst liegen nicht im Repo.

### Grafik-Werkstatt im Launcher (Branch `hd-workshop`, gebaut 14.11., Spieltest steht aus)
**Bedienung:** Im Launcher unter „Grafik“ das Häkchen **„HD-Texturen (KI)“** und der Knopf **„Erzeugen…“** (danach „Neu erzeugen…“). Erzeugt wird nur auf Knopfdruck bzw. nach Rückfrage beim Anhaken. Fortschrittsfenster mit Balken, „x von y Texturen“, Restzeit und „Abbrechen“. Registry: `HDTextures` (0/1).

**Ablauf** (`EmperorLauncher/TextureWorkshop.*`, `HdWorkshopCore.hpp`, `HdImage.hpp`, `TextureWorkshopUi.hpp`):
- Liest alle `Textures\*.tga` aus den 3DDATA-Archiven (je Name die neueste; Archive mit Mod- oder HD-Markierung zählen nicht) und die Bodentextur-Liste aus den `test.xbf` der Karten (MAPS-Archive).
- Sortiert: Icons (mit `Grey_`-Gegenstück, meist 64×64, dazu Wurm/Todeshand 60×60 und Guild Maker 54×50) → Effekte (auslassen: `!`, `@`, `%` am Anfang, flash/spot/halo/beam/glow/muzzle) → Boden → Modell-Texturen. Ausgelassen: kleiner als 16 oder größer als 256 px (`ground.tga` = Kampagnen-Karte, `ring1_512.tga` = Oberfläche der Kampagnenkarte, `arrw_nw.tga` = Sammelbild mit Pfeilen/Markierungen), 8×8-Farbfelder, nur Magenta, ein Palettenbild.
- In Paketen zu 48 Stück: Vorbereiten → `hdtools\realesrgan-ncnn-vulkan.exe` (ohne Fenster, Ausgabe in `hdtextures\realesrgan.log`) → Nachbearbeitung in bis zu 4 Threads → direkt ins Archiv schreiben (wenig Speicher, der Launcher ist 32 Bit).
- Ergebnis: `<Spiel>\hdtextures\3DDATA_HD_01.RFH/.RFD`, `_02` … (je ≤ 40 MB, gepackt) mit Markierung `EmperorSpice\HDTextures.txt`, zusammen ca. 200 MB. Beim „Spielen“ mit Häkchen wird es als nächstes freies `3DDATA00xx` nach DATA verschoben, ohne Häkchen wieder heraus (dahinterliegende Archive rücken nach). Mods gewinnen weiter, weil ihre Einträge neuer sind.

**Rezepte** (aus den Test-Mods, im Spiel getestet):
- **Icons:** Scanlines entfernen (vertikaler [1,2,1]/4-Filter), Real-ESRGAN x4plus 4-fach, Lanczos auf doppelte Größe (128 px). Gefiel besser als 3D-Neu-Rendern.
- **Texturen:** Magenta mit Nachbarfarben füllen → Real-ESRGAN 4-fach → „Remaster dezent“ (Relief 0.45, Staub 0.6, Kanten 0.6, Struktur 0.8) → Lanczos auf **2-fach** (4-fach treppte; Mipmaps waren nicht die Ursache) → **Hausfarbe** zurück: Pixel, die im Original reines Blau sind (R=G=0), werden wieder exakt reines Blau in den Original-Stufen, sonst färbt das Spiel sie nicht in der Spielerfarbe → Magenta-Schlüssel exakt zurück (erst ganz am Ende, so gibt es keine rosa Ränder) → Alpha aus dem Original hochskaliert.
- **Boden** (176 Texturen, gekachelt): Wrap-Padding, Real-ESRGAN **4-fach, ohne Remaster**, zuschneiden, feine dunkle Linien nur in glatten Sandflächen dämpfen (sonst Linienraster auf Sandrampen). Fels, Klippen, Eis bleiben.

**Geprüft:** Rechenkern unter Linux gegen die Test-Mods (Boden praktisch gleich, Abweichung 0,3; Icons/Gebäude sichtbar gleich, Unterschiede nur durch ncnn statt PyTorch und anderes Rauschen). Windows-Teil mit MinGW unter Wine: Real-ESRGAN-Start, Abbrechen (Prozess wird beendet, Arbeitsordner gelöscht), Fehlermeldung ohne Vulkan, kompletter Lauf über die Launcher-Oberfläche, Ein-/Ausschalten beim „Spielen“. Prüfwerkzeug: `tools/hdworkshop-check/` (läuft mit der Linux-Version von Real-ESRGAN).

**Mitgeliefert:** `hdtools\` (38 MB) aus dem offiziellen Real-ESRGAN-Release v0.2.5.0, per SHA256 geprüft von `fetch-hdtools.ps1`: Programm, `vcomp140.dll`, Modell x4plus, `LICENSES.txt`. Ohne Vulkan-Treiber gibt es eine Fehlermeldung (kein Ersatzweg).

**Spiel hing beim Hauptmenü (15.11.), behoben:** Das Spiel liest jedes 3DDATA-Archiv beim Start **komplett in den Speicher** (Game.exe `0x403bf7`: `_stat` → `malloc(Dateigröße)` → `fread`), und Game.exe ist 32 Bit ohne „Large Address Aware“. Ein 340-MB-Archiv am Stück ließ sich nicht anlegen, das Spiel blieb nach „ResourceLibrary Initialise data\maps“ stehen. Jetzt: Einträge zlib-gepackt wie im Original (miniz, Stufe 9, ca. 59 % der Rohgröße) und aufgeteilt in Teile zu höchstens 40 MB (`hdtextures\3DDATA_HD_01…`, jedes mit Markierung, `version.txt` mit der Rezeptversion). Alte Ergebnisse werden beim Neu-Erzeugen gelöscht, ohne passende Version gilt „nicht erzeugt“. Falls der Speicher trotzdem knapp wird: Ausweg wäre ein Hook, der unsere Teile nicht vorlädt.

**Eigentliche Ursache gefunden (15.11., per TextureTrace):** Das Spiel hing direkt nach dem Laden von `Standard.tga`, der **Schrift-Textur**. Schriften schneidet das Spiel nach Pixelpositionen aus, eine doppelt so große Schrift-Textur bringt es durcheinander. Schrift-Texturen (`font*`, `small*`, `standard*`: font3d, font3dsmall, small, small0, small1, Standard) bleiben jetzt original (Rezept v4). Packen und Aufteilen bleibt trotzdem drin (spart Speicher).

**UI-Markierungen bleiben original (15.11., Rezept v5):** Ringe (Auswahl, Reichweite, Reparatur), Wegpunkt-Pfeile (`waypointchevron`, `vectorchevron`), `powerbar`, Icon-Sammelbilder (`hkicons3`), Sprachflaggen (`Flag_GR/KO/UK/USA`): Relief und Staub des Remasters passen nicht zu flacher UI-Grafik (Hinweis vom Projektinhaber: grüner Ring). Die Hausflagge `at_flag*` ist eine echte Modell-Textur und bleibt im Rezept.

**Erstes Match mit HD-Texturen (15.11.):** läuft. Ruckel-Protokoll: nach dem Laden 30 s mit einigen Rucklern (bis 617 ms, Nachladen), danach durchgehend ~60 fps, einzelne Bilder 50–80 ms, ein Hänger 186 ms kurz nach einer Marke (viele Einheiten losgeschickt).

**Originalfarben (15.11., Rezept v6):** Hinweis des Projektinhabers: hochgerechnete Texturen wirken kräftiger als das Original. Gemessen: der Staub des Remasters färbt neutrales Metall bräunlich (Bauhof-Platte), die KI vertieft dunkle Bereiche. Neuer Schritt `restoreColour` (HdImage.hpp): die geglättete Farbe (Cb/Cr) des Ergebnisses wird durch die geglättete Farbe des Originals ersetzt (Radius ca. 1 Original-Pixel), dazu die geglättete Helligkeit (Radius ca. 2 Original-Pixel) – Icons und Boden voll, Modell-Texturen zur Hälfte (Relief bleibt). Schärfe und Details bleiben. Danach liegen Farbkraft und Helligkeit der Testtexturen auf dem Original (Abweichung meist unter 1 %).

**Erster Praxiswert:** Erzeugen dauerte beim Projektinhaber (RX 7800 XT) etwa **5 Minuten**.

**Noch offen:** Spieltest im Spiel (Aussehen aller Völker, Speicher). Nebenbei behoben: Absturz des Launchers, wenn das Grafik-Paket eine Datei nicht kopieren kann (statt Meldung).

### Roadmap (vom Projektinhaber bestätigt, Schwerpunkt: **bessere Grafik**)
1. **Bild:** Grafikstil HD (PR #10). Höchste Modell-Detailstufe erzwingen: **untersucht, bringt nichts** (H0/H1/H2/M3 sind Schadensstufen, die Detailstufe steht schon auf High, siehe reverse-engineering.md). Bleibt: eventuell Icons aus den 3D-Modellen neu rendern (groß).
2. **Steuerung:** Komfortfunktionen. Was der Projektinhaber vermisst, ist noch nicht gefragt.
3. **Technik:** Der Launcher soll beim ersten Start die Monitorauflösung vorschlagen statt 1280×720. Das ist klein und wirkt groß. Außerdem Multiplayer ohne Portfreigabe (schwer: Vermittlungsserver oder ZeroTier/Tailscale) und Speicherstände in „Dokumente“.
4. **Gefühl:** Effekte und Stimmung (zum Teil schon im HD-Preset).

### Launcher-Umbau (gebaut 15.11., Branch `launcher-redesign`)
- Fenster 920×600: oben Kopfband mit Banner und Schalter **„Dunkles/Helles Design“**, links Navigation, rechts die gewählte Seite, unten Statuszeile (Auflösung · Grafikstil · HD-Texturen · Mods · Mehrspieler-Client) und **„Spielen“** immer sichtbar. Versionsnummer und Links unten in der Navigation.
- Seiten: **Start** (Willkommen, Sprache, Desktop-Verknüpfung, Hilfe-Hinweis) · **Grafik** (Bild, Bewegung, HD-Texturen mit Status „Erzeugt am … · … MB“) · **Mehrspieler** · **Mods & Extras** · **Problemlösung** (Mauszeiger, Maus festhalten, je mit Erklärung) · **Protokoll** (Debug-Log, Beim Start pausieren).
- Hell/Dunkel: Registry `LauncherTheme` (0 = wie Windows, 1 = hell, 2 = dunkel); Standard folgt der Windows-Einstellung „App-Modus“. Titelleiste dunkel per DWM. Häkchen und Optionsknöpfe sind eigene Steuerelemente (`SpiceCheck` in `LauncherUi.hpp`, verstehen BM_GETCHECK/SETCHECK), Knöpfe und Navigation owner-drawn; Auswahllisten und Eingabefeld bleiben Windows-Steuerelemente mit Windows' Dunkel-Design (`DarkMode_CFD`).
- Tastatur: Tab/Pfeiltasten zwischen den Steuerelementen (IsDialogMessage).
- Unter Wine geprüft (alle Seiten, beide Designs, Umschalten wird gespeichert). Unter Wine bleiben Auswahllisten hell umrandet; unter Windows 10/11 sollten sie dunkel sein (im Test prüfen).

### Für später notiert (14.11.)
- **Große Oberflächen-Texturen** mitnehmen, wenn Seitenleiste/Menüs drankommen: `ground.tga` (512×512, gemalter Sand/Fels, vermutlich Hintergrund der Kampagnenkarte) und `ring1_512.tga` (512×512, Oberfläche der Kampagnenkarte mit Bogen, Kugeln, Schriftzug „CAMPAIGN MAP“). Schrift braucht eine eigene Behandlung, die KI verschmiert sie. `arrw_nw.tga` (384×1584, Sammelbild mit Pfeilen/Markierungen auf Magenta) bleibt pixelgenau original.

### Problem des Originals: Wegfindung (gemeldet vom Projektinhaber, 14.11., noch nicht untersucht)
Quelle ist bisher nur eine KI-Zusammenfassung aus einer Websuche (verweist u. a. auf FED2k), also noch nicht bestätigt. Beschriebene Probleme:
- Große Einheiten (z. B. Minotaurus der Atreides) bleiben an kleinen Hindernissen hängen, drehen kurz vor dem Ziel um oder laufen in die falsche Richtung.
- Sammler blockieren sich an Raffinerien und schmalen Klippenrampen.
- Gemischte Gruppen: schnelle Einheiten rennen voraus, langsame drehen sich an Engstellen im Kreis.
- Ruckler/Hänger, wenn große Gruppen Befehle bekommen und die Ziellinien („target lines“) gezeichnet werden. Bekannter Workaround: Ziellinien im Optionsmenü ausschalten.

**Ruckel-Protokoll (gebaut 14.11., PR #12):** `EmperorHooks/PerfLog.cpp`, im Launcher unter „Fehlersuche“ → „Ruckel-Protokoll“ (Registry `PerfLog`, vorerst standardmäßig an). Misst in `EndScene` die Zeit zwischen zwei Bildern, nur in Missionen (Flag `0x817c0c`). Schreibt nach `data\emperor.txt`: jedes Bild über 100 ms (max. 20 Zeilen je 30 s, mit Hinweis, wenn das Spiel im Hintergrund war), alle 30 s eine Zusammenfassung (fps, langsamstes Bild, Ruckler > 50 ms, Hänger > 100 ms), Missionsstart/-ende und eine Marke per **Strg+Umschalt+L**. Ob die Ziellinien an sind, steht nicht im Log: Die Option `ShowTargetLines` liegt in einer Einstellungstabelle (Zugriff bei `0x4f729d`, `0x4beacb`), das ist noch nicht entschlüsselt. Deshalb im Test einmal mit und einmal ohne Ziellinien spielen.

**Protokoll abschaltbar (14.11., PR #12):** Haken „Protokoll (emperor.txt)“ unter „Fehlersuche“ (Registry `LogFile`, vorerst an). Aus = es wird nichts auf die Platte geschrieben, ein altes `emperor.txt` wird gelöscht, das Ruckel-Protokoll ist dann auch aus (ausgegraut). Wunsch des Projektinhabers: Für das fertige Release soll Protokollieren optional sein, weil Spieler das nicht mögen. **Vor dem Release entscheiden, ob beides standardmäßig aus sein soll** (dann bei Problemen: „Haken setzen, Fehler nachstellen, emperor.txt schicken“).

**Debug-Log (15.11., PR #12):** Ein Haken „Debug-Log“ unter „Fehlersuche“ ersetzt „Protokoll“ und „Ruckel-Protokoll“ (Registry `DebugLog`, übernimmt den alten Wert `LogFile`; vorerst standardmäßig an). Aus = nichts wird geschrieben, alte Dateien werden gelöscht. An = alles:
- `emperor.txt`: Uhrzeit vor jeder Zeile; Steckbrief beim Start (Launcher-Version, Windows/Wine, CPU, RAM, Grafikkarte + Treiber, Desktop-Modus, alle Launcher-Einstellungen, Game.exe, Archive in DATA mit Kennzeichnung [mods]/[HD textures]/[HD fonts], Speicher); Spielmeldungen; Ruckler (PerfLog); geladene Texturen bis zur ersten Mission (TextureTrace); Speicher alle 60 s und beim Missionsstart (genutzt, freier Adressraum, größter freier Block); **Hänger-Wächter** (15 s kein Bild und keine Logzeile → Stelle im Hauptthread mit Aufrufkette, bis zu 6 Meldungen); **Absturz-Bericht** (Ausnahme, Modul+Offset, Register, Aufrufkette) und `emperor_crash.dmp` (Minidump). Code: `EmperorHooks/DebugLog.cpp`, `Log.cpp`.
- `emperor_launcher.txt` (`EmperorLauncher/LauncherLog.hpp`): Version, Ordner, Game.exe-MD5, Einstellungen beim Spielen, Ergebnis von Grafik-Paket/Schrift/Mods/HD-Texturen, Grafik-Werkstatt (Dauer, Fehler), Start und Exit-Code von Game.exe.
- Unter Wine getestet: Steckbrief, Hänger-Meldung mit richtiger Aufrufkette, Absturz-Bericht mit Dump.
- Karte und Spieler stehen schon in den Spielmeldungen („Map: …“, „gSetupInit list…“).

**Auswahl-Limit 64 (15.11.):** Beim Rahmen-Aufziehen sind höchstens 64 Einheiten auswählbar. Das ist in Game.exe die Größe fester Listen, keine einzelne Zahl (Details in `reverse-engineering.md`). Anheben wäre ein großer, riskanter Umbau (auch Multiplayer/Spielstände). Das eigentliche Problem des Projektinhabers: nicht ausgewählte eigene Einheiten machen keinen Platz, und die ausgewählten verkeilen sich. Ansatz für später: Ausweich-Verhalten untersuchen (warum stehende eigene Einheiten nicht ausweichen).

**rules.txt geprüft (15.11.):** `MODEL0001` ist die Original-rules.txt, `MODEL0002` der Patch 1.09 (ändert nur drei Werte). Es gibt **keine Wegfindungs-Werte** (Wartezeit, Ausweichen, Neuberechnung). Bewegung betreffen nur `Speed`, `TurnRate`, `Size` (1–3), `CanMoveAnyDirection`, `Crushable`/`Crushes`. Ansatz 2 per Mod-Datei entfällt damit, die Wegfindung muss in Game.exe angegangen werden.

**Stau-Melder (15.11., gehört zum Debug-Log, PR #14):** `EmperorHooks/StuckLog.cpp` hängt sich an den Bewegungsschritt der Einheiten (`0x562f00`, nur mitlesen). Einheiten ohne Fahrbefehl (z. B. wartend am Sammelpunkt) rufen ihn nicht auf und werden nicht gemeldet. In `emperor.txt`:
- `Stau: FEST …`: Einheit kommt 8 s keine Viertel-Kachel voran, obwohl sie laufen will. Mit Typ, Seite, Feld, Ziel, nächstem Wegfeld und allem, was dort und auf dem eigenen Feld steht, jeweils mit „steht“ (kein Fahrbefehl), „laeuft“ oder „FEST“. Die Spielerseite steht einmal im Log.
- `Stau: frei/angekommen/aufgegeben … nach N s`: wie der Stau für diese Einheit endete („aufgegeben“ = hörte ohne Durchkommen auf zu laufen: aufgegeben, neuer Befehl oder zerstört; erscheint 10 s später).
- `Stau-Lage` alle 10 s, solange etwas fest ist: Anzahl, Bereich, die drei Felder, auf die die meisten warten, und was dort steht. `Stau-Minute`: Summen.
- Höchstens 150 Einzelmeldungen pro Minute. Mit einer Simulation (124 Einheiten, 64 mit Befehl) unter Wine geprüft, noch nicht im Spiel. Für Tests: **Strg+Umschalt+L** kurz vor dem Losschicken setzt eine Marke ins Log.

Mögliche Ansätze (erst prüfen, was davon im Spiel nachstellbar ist):
1. **Ziellinien-Ruckler:** am ehesten lösbar. In Game.exe die Zeichenroutine der Ziellinien suchen und prüfen, ob sie pro Einheit und Bild zu viel tut (Hook wie bei CameraZoom). Notfalls im Launcher eine Option „Ziellinien aus“.
2. **Sammler-Stau:** ~~Werte in `rules.txt`~~ gibt es nicht (siehe oben). Mit dem Stau-Melder Fälle sammeln.
3. **Wegfindung selbst** (Minotaurus, Gruppen): schwer. Dafür müsste der Pfadsucher in Game.exe gefunden und verstanden werden. Erst Fälle sammeln (Karte, Einheit, Stelle) und Speicherstände, mit denen man es nachstellen kann.
4. Prüfen, ob die Bildrate (dgVoodoo/FPS-Grenze) das Verhalten beeinflusst.

### Grundverständnis Game.exe: Symbol-Landkarte (15.11., Teil 1)
`tools/re/symbols.py` erzeugt aus der eigenen Game.exe eine Landkarte in `docs/re/` (nur Adressen, Namen, eigene Notizen; kein Spielcode, keine Spieltexte). Stand: 6.342 Funktionen gefunden, **1.194 (18,8 %) mit Namen**, 309 einer der 63 Quelldateien der Entwickler zugeordnet (Pfade wie `Dune3\Model\unit.cpp` stehen noch in Game.exe), 343 Vtables, davon 35 einer Klasse zugeordnet (33 Klassen, u. a. alle Einheitenklassen; `0x5d4f18` ist der Sandsturm), 131 Felder des Einheitentyps aus den rules.txt-Schlüsseln, 360 Sprungmarken für Skript-Befehle und rules-Schlüssel. Werkzeuge: radare2 (Ubuntu-Paket) mit `docs/re/game109.r2`, Ghidra-Importskript, Decompiler-Helfer mit angr (`tools/re/decompile.py`, Ausgabe nur lokal). Ghidra selbst ließ sich hier nicht laden (Netz-Richtlinie), angr ersetzt den Decompiler.
Teil 2 (Entdecker-Modus im Spiel: Einheiten-Speicher ins Log, Funktions-Spur bei Aktionen) braucht Tests des Projektinhabers.

### Code-Review seit v1.1 (15.11.)
Unabhängiger Prüfer, Funde nachgeprüft, Punkte 1–8 behoben:
1. Missions-Abfrage las nur das unterste Byte eines Zeigers (`0x817c0c`): in etwa jeder 16.–32. Mission falsch, im Multiplayer Desync. Jetzt überall `GameState.hpp`.
2. GroupMove: Zustand wird bei einer neuen Partie zurückgesetzt (neuer Netzmanager oder Tickzähler zurück).
3. GroupMove: Einheiten werden über ihre Spiel-Id geprüft, nicht nur über die Adresse (wiederverwendete Adresse einer zerstörten Einheit erbt nichts). Simuliert.
4. GroupMove: Formationsziel nur für das eigene Befehlspaket; Abstand mit `sqrt` statt CRT-`hypot`.
5. Werkstatt: Fehler in den Arbeits-Threads (z. B. Speicher voll) werden gemeldet statt Absturz.
6. Mod- und HD-Archive: Schreibfehler beim Schließen (Platte voll) werden erkannt, halbe Dateien gelöscht.
7. Archive verschieben/umnummerieren: schlägt der zweite Schritt fehl, wird der erste zurückgenommen (kein getrenntes RFD/RFH-Paar). Getestet.
8. Fortschrittsfenster `std::atomic<bool>`, Größenanzeige ignoriert Lesefehler.
Offen (Entscheidung): Gleichheit der Einstellungen im Multiplayer wird nicht geprüft; Versionsanzeige steht noch auf v1.1 bis zum Release.

### Grundregel: alles multiplayer-fest (Projektinhaber, 15.11.)
Ziel ist später ein einfaches Matchmaking (Spieler finden sich über eine Webseite oder den Launcher). Deshalb:
- Was nur ein Spieler sieht (Grafik, Zoom, Schrift, HD-Texturen, Logs, Info-Texte), darf jeder selbst einstellen.
- Was das Spielgeschehen ändert (z. B. Gruppenbewegung), rechnet **nur mit Spiel-Ticks** (`[[0x7cb9d4]+0x14]`), Spieldaten und der Befehlsreihenfolge: keine echte Uhrzeit, kein eigener Zufall, Container mit fester Reihenfolge. Der Host legt fest, was an ist; alle prüfen beim Start Version und Einstellungen. Tastenkürzel zum Umschalten gibt es im Multiplayer nicht.
- Matchmaking, Stand der Überlegung: eine Liste „wer ist online / wer sucht ein Spiel“ geht mit normalem Webspace. Für die Lobby im Spiel (Westwood-Online-Ersatz aus Reborn) und die Weiterleitung ohne Portfreigabe braucht es einen VPS (ca. 4–6 € im Monat). Dazu gehören Betrieb, Impressum/Datenschutz (IP-Adressen, Namen) und bei Chat Moderation. Größtes Risiko ist eine leere Lobby, also mit der Community planen (Discord, FED2k, ggf. mit Reborn).

### Geplant: Gruppenbewegung und Taktikband (besprochen 15.11.)
**Schritt 1, Gruppenbewegung** (eine Funktion, nur Befehle des Spielers, nur Einzelspieler):
- Formation nach „Magic Box“: bei langen Wegen Abstände zur Gruppenmitte behalten, sehr verstreute Gruppen am Ziel zusammenziehen, bei kurzen Wegen (Ziel innerhalb der Gruppenfläche) auf den Punkt.
- Gemeinsam ankommen: Tempo je Einheit so, dass alle zusammen ankommen. Untergrenze ~50 % des eigenen Tempos, festgefahrene Einheiten zählen nicht mit, Flugeinheiten ausgenommen, etwa jede Sekunde neu berechnet.
- Test: Haken im Launcher (anfangs aus) und **Strg+Umschalt+F** zum Umschalten im Spiel, Zeilen im Debug-Log.
- Ansatzpunkte: Befehls-Ausführer `0x4c3900`, Aufruf je Einheit `0x4c47fe`, Unit::GetSpeed `0x564d30` (siehe reverse-engineering.md).

**Gebaut (15.11., PR #14, noch nicht im Spiel getestet):** `EmperorHooks/GroupMove.cpp`. Launcher: „Mods & Extras“ → „Gruppenbewegung: Formation halten, gemeinsam ankommen (Test)“ (Registry `GroupMove`, aus). Die Hooks sind aktiv, wenn der Haken oder das Debug-Log an ist. **Strg+Umschalt+F** schaltet im Gefecht um, mit Info-Text im Spiel. Debug-Log-Zeilen: `Gruppe #n: … Einheiten, Ziel …, Gruppenbewegung an/aus, Formation` und `Gruppe #n fertig: x/y angekommen | erste, 90 %, letzte, Streuung`. Die Messung läuft auch bei „aus“, so lassen sich beide Varianten am selben Spielstand vergleichen. **Multiplayer-fest gerechnet** (Spiel-Ticks statt Uhrzeit; in der Simulation mit ungleichmäßig laufender Uhr nach 300 Ticks identische Positionen), **keine Sperre im Multiplayer** (Wunsch des Projektinhabers). Sie wirkt auf die Befehle **aller** menschlichen Spieler, also jene, die über die Befehlswarteschlange laufen (Aufruf aus `0x50a280`), damit jeder Rechner dieselben Befehle umformt. Befehle der KI laufen direkt und bleiben unverändert. Strg+Umschalt+F schaltet im Multiplayer nicht um (Info-Text: „nur über den Launcher, alle gleich“).
- Launcher, Reiter Mehrspieler: Übersicht „Muss bei allen Spielern gleich sein“ (Version, Gruppenbewegung, Mods).
- Debug-Log für den Multiplayer: `Befehl Tick n: Typ, Seite, Einheiten, Ziel` für jeden Spielerbefehl und alle 150 Ticks `Sync Tick n: Prüfsumme (Objekte)` über alle Objekte (Id und Position). Laufen zwei Spiele auseinander, die `emperor.txt` beider Spieler vergleichen: Der erste Tick mit unterschiedlicher Prüfsumme zeigt den Zeitpunkt, die Befehle davor die mögliche Ursache. Simulation unter Wine (20 Einheiten, vorne langsam, hinten schnell): Streuung der Ankunft 25,7 s → 8,3 s; eine festgefahrene Einheit bremst die anderen nicht. Rest-Streuung kommt von der Untergrenze 50 % des eigenen Tempos.

**Spieltest 27.12.: wirkungslos im Einzelspieler.** Befehle laufen dort nicht über die Warteschlange, deshalb hat die alte `GroupMove.cpp` keinen einzigen Befehl erkannt. Das Spiel hat aber eine eigene Formation mit gleichem Tempo (Taste J halten und Ziel anklicken). Test des Projektinhabers am 28.12.: Die Einheiten bleiben zusammen und kommen gemeinsam an.

**Neu gebaut (28.12., im Spiel noch nicht getestet), ersetzt alles oben unter „Gebaut (15.11.)“:**
- `GroupMove.cpp`: Jeder normale Gruppenbefehl nutzt die eingebaute Formation. Ausnahmen: Klick in die eigene Gruppe (sammeln, wie im Original) und sehr verstreute Gruppen (gleiches Tempo, Plätze am Ziel). Einmal **J** drücken schaltet um, mit Meldung im Spiel („Formation: AN/AUS“, Wunsch des Projektinhabers), auch im Mehrspieler; der Haken im Launcher ist der Startzustand. Strg+Umschalt+F gibt es nicht mehr. Die Wahl steckt im Befehl, deshalb muss die Einstellung **nicht** bei allen gleich sein. Standard: an. Das Debug-Log misst weiter (`Befehl Tick`, `Gruppe #n`).
- `PathTuning.cpp` („Weniger Warten und Blockieren“, Registry `PathTuning`, Standard: an): Blockierte Einheiten warten 8–23 statt 17–51 Ticks. Die Wegsuche weicht blockierten Einheiten der eigenen Gruppe aus. Ändert das Spielgeschehen, muss im Mehrspieler bei allen gleich sein (steht in der Übersicht).
- Geprüft: Simulation unter Wine mit der echten Game.exe (gepatchter Code für Befehlstyp, Wartezeit und Wegkosten ausgeführt, an und aus), Launcher-Seiten angesehen.

**Info-Texte im Spiel** (`EmperorHooks/GameMessage.cpp`, über die Meldungszeile des Spiels): Gruppenbewegung an/aus, Debug-Log-Marke (Strg+Umschalt+L), Geld-Cheat (+25.000 / im Mehrspieler nicht verfügbar). Sprache wie im Launcher, Texte ohne Umlaute.

**Schritt 2, Taktikband (später):** eigene Leiste unten im Gefecht mit eigenen Icons, gezeichnet im D3D7-Hook. Ein Klick legt fest, wie der **nächste** Befehl ausgeführt wird (z. B. Gruppenbewegung), das Ziel bestimmt weiter das Spiel. Symbol neben dem Cursor statt Cursor-Tausch. Weitere Knöpfe für vorhandene Befehle (Bewachen, Verteilen, Einsetzen …), die multiplayer-sicher sind, weil es Original-Befehle sind. Wichtig: keine verschluckten Klicks, Breitbild und alle Auflösungen.

### Radar flackert an Klippen: Ursache gefunden, Beruhigung gebaut (15.11.)
Ursache (aus Game.exe gelesen): An der Sichtgrenze, die an Klippen wegen der Höhe verläuft, wechseln Felder ständig zwischen „Nebel“ (dunkler) und „sichtbar“, weil der Nebel nachwächst (`FogRegrowRate`) und die Sicht neu berechnet wird. Original-Verhalten. `EmperorHooks/RadarCalm.cpp`: Ein Feld, das im Nebel war, bleibt auf dem Radar Nebel, bis es 2,5 s am Stück sichtbar ist. Das Radar zeigt also nie mehr als man sieht (keine Gegner im Nebel), nur die Sichtkante kommt etwas später. Nur Anzeige, im Multiplayer unbedenklich. Launcher: „Mods & Extras“ → „Ruhigeres Radar“ (Registry `RadarCalm`, standardmäßig an). Simuliert, im Spiel ungetestet. Bestätigungstest ohne Build: `FogRegrowRate` per Mod hochsetzen, dann sollte das Flackern auch ohne Beruhigung verschwinden.

### (Alt) Bug: Radar flackert an Klippen (gemeldet 15.11.)
An Klippen und Abhängen wechseln im Radar einzelne Pixel hin und her, als wüsste das Radar nicht, wo Klippe und Sand aufhören (Screenshots vom Projektinhaber). ReShade ist es nicht (aus = Fehler bleibt). Die HD-Werkstatt ist es vermutlich auch nicht: Die Radar-Texturen (`!05%RadarRing`, `!05%radarline_32`, `!05%map*`) beginnen mit `!` und werden ausgelassen, das Radarbild selbst erzeugt das Spiel zur Laufzeit. Noch zu testen: Grafikstil „Original“ (ohne dgVoodoo-2x/Lanczos) und eine 4:3-Auflösung (ohne Breitbild-Seitenleiste). Bleibt es, liegt es am Spiel: dann den Radar-Code in Game.exe suchen (Strings „Radar“, „No radar sweep mesh …“, `Radar\%s.ini`).

### Wegfindung: Befund aus dem ersten Stau-Test (15.11.)
Log vom Projektinhaber (Karte #M30 Da'Ja Sada, ~150 eigene Einheiten): 82 Meldungen, fast alle nach 8–19 s frei, nie mehr als 3 gleichzeitig fest. Blockiert wurden die eigenen Einheiten fast immer von anderen **laufenden** eigenen Einheiten nahe dem Ziel, kaum von stehenden. Der Projektinhaber beschreibt es so: Die Einheiten laufen chaotisch los und kommen nur einzeln an, bis sie sich durchgeschoben haben. Kriechen oder Pendeln im Pulk erkennt der Melder bisher nicht (Messung startet bei jeder kleinen Bewegung neu). Gewünscht: **Formation behalten** und **gleiches Tempo** (langsamste Einheit), zuerst nur Einzelspieler und abschaltbar. Spielstände `Test.igs`, `Test2.igs`, `Test3.igs` liegen beim Projektinhaber.

### Ausprobiert und verworfen
- Bodentexturen der Karten hochrechnen: Das Spiel lädt `test.tga` zwar in jeder Größe, aber man sieht keinen Unterschied (siehe reverse-engineering.md).
- Icons 2x hochrechnen: kaum besser, die Vorlage hat nur 64 px.
- Einheiten- und Gebäudetexturen 2x hochrechnen (früher Test mit 3DDATA0004): nur mäßiger Gewinn.
- „Standard“-Schrift 2x: Menüs werden doppelt zu groß, weil das Spiel diese Schrift selbst skaliert.
- dgVoodoo-MSAA: Das Spiel hängt sich auf.

### Installer & Launcher robuster (gebaut 23.12., aus dem Code-Review)
- **Installer:** CD-Abfrage mit „Abbrechen“; vorhandene Dateien werden überschrieben (zweiter Versuch stürzte vorher ab); Fehler werden gemeldet statt Absturz; der Hilfsordner `_iso_disc1` wird immer entfernt; die Patch-Datei wird vor dem Kopieren gesucht. Eine vorhandene `Game.exe` liegt während der Installation als `Game.exe.previous` daneben und kommt bei Abbruch oder Fehler zurück; gab es keine, bleibt keine halbe `Game.exe` liegen und der nächste Start bietet die Installation erneut an. Nach dem Patchen wird die Game.exe-MD5 geprüft (`7dc4fda…`), sonst klare Meldung „Patch 1.09 wurde nicht eingespielt“. Rückgabewert des Patches und Ablauf stehen in `emperor_launcher.txt` („Install: …“). Texte nennen `EmperorSpice.exe` statt `EmperorReborn.exe`. Schreibgeschützte Dateien werden ersetzt, verständliche Meldungen statt „assert failed“. Mit MinGW + Wine durchgespielt (nachgebaute ISOs und Patch-Attrappe, nicht der echte Patch): frisch, erneut, abgebrochen, kaputte ISO, kaputter/fehlender Patch, Schreibfehler.
- **Launcher-Log heißt `emperor_launcher.txt`:** Der Patch 1.09 legt selbst eine `LAUNCHER.TXT` im Spielordner an, und der Launcher hielt `launcher.txt` dabei offen (nur wenn `data` beim Start schon existierte). Verdacht: Das war die Ursache des Fehlversuchs vom 23.12., nicht nachgestellt.
- **Wine im Cloud-Container:** stürzt mit der normalen Umgebung ab („free(): invalid pointer“), läuft mit leerer: `env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=… wine …`.
- **ISO-Leser:** nur einfache Dateinamen (kein `..`, keine Pfadzeichen), Namenslänge und Verzeichnisgröße werden geprüft. Unter Linux mit selbst gebauten ISOs getestet (normal: gleich wie vorher; präparierter Name und kaputte Länge: abgewiesen, nichts außerhalb geschrieben).
- **Grafik-Paket:** Shader im Spielordner werden durch neuere aus dem Release ersetzt (`update_existing`), Presets bleiben wie vom Spieler eingestellt.
- **HD-Texturen:** Einschalten ist alles oder nichts (bei Fehler werden schon verschobene Teile zurückgelegt); Ausschalten löscht keine Cache-Teile mehr (ein halber Zustand wird wieder vollständig). Unter Linux simuliert.
- **Erster Start:** Auflösung = größte 16:9-Auflösung, die auf den Hauptmonitor passt (statt 1280×720), ab 1440p dazu große Meldungen.
- Nicht gemacht: Spielordner direkt an den Patch übergeben (ohne Spieldateien nicht testbar), Neu-Erzeugen der HD-Texturen erst in einen Ausweichordner, Einzel-Instanz-Sperre, Originalbyte-Prüfung für Geld-Cheat/LargeFont.

### Automatisches Speichern (gebaut 24.12., von Patrick am 27.12. im Spiel getestet: klappt)
- Launcher: „Mods & Extras“ → „Im Einzelspieler automatisch speichern, alle … Minuten“ (3/5/10/15/20/30). Registry `AutoSave` (aus), `AutoSaveMinutes` (5). Code: `EmperorHooks/AutoSave.cpp`, Namen in `AutoSaveName.hpp`.
- Nutzt die Speicherfunktion des Spiels, direkt nach einem Spielschritt. Gezählt wird nur gespielte Zeit (Menü = Pause); ein neues Gefecht oder ein geladener Stand beginnt von vorn. Nie im Mehrspieler und nicht, wenn das Gefecht gerade endet.
- **Namen:** `<Haus> <Karte> <Tag-Monat> <Uhrzeit>`, z. B. „Atreides Aprit Chard 27-12 12h15“ (Patrick, 27.12.: ohne „Auto“, Datum kürzer). Passt der Name nicht ins Namensfeld, wird das Haus abgekürzt (Atr/Ord/Hark), danach die Karte gekürzt. Kartenname in der Sprache des Spiels; Sondermissionen (Heighliner, Heimatverteidigung …) haben eigene Namen. Keine Umlaute, keine Punkte (das Spiel schneidet Namen am ersten Punkt ab).
- **Aufräumen:** Es bleiben die 3 neuesten je Haus und Karte, insgesamt höchstens 12. Welche Dateien von uns sind, steht mit Größe und Zeit in `saves\EmperorSpice_autosaves.txt`; hat der Spieler einen dieser Stände selbst überschrieben, wird er nicht mehr gelöscht.
- Geprüft: Simulation unter Wine mit der echten Game.exe im Speicher (echte Datei- und Kartennamen-Funktionen, nachgebildet waren Spielschritt, Texttabelle und Spielstand-Inhalt) und Launcher-Seite.
- **Test im Spiel:** Haken an, 3 Minuten, Debug-Log an. Kampagne und Gefecht spielen, einen Stand laden, Mission beenden. Im Log: Zeilen „AutoSave: saved … (KB, ms)“. Achten auf: Ruckler, Ton beim Speichern, Speichern mitten in einer Skript-Szene.

### Bekannte Punkte
- **Installation (Test des Projektinhabers, 23.12.):** Erster Versuch „Ja = CDs“ ohne CD → Endlosschleife in der CD-Abfrage (kein Abbrechen). Danach Installation aus ISO-Dateien: Patch-Warnung „Missing or Invalid Registry/INI entry“, Game.exe blieb ungepatcht (MD5 `0514d2f0…`, `EM109DE.EXE` MD5 `1fd4a87b…`, 5.843.383 Bytes), der Launcher meldete trotzdem Erfolg. Ein weiterer Versuch endete mit stillem Schließen. Nach Löschen von `data` lief die Installation sauber durch. Ursache nicht geklärt (der deutsche Patch sucht `HKLM\SOFTWARE\Westwood\Emperor` `InstallPath`, also denselben Eintrag, den der Launcher setzt). Behandelt unter „Installer & Launcher robuster“.
- CD-Prüfung (`EmperorHooks/DoCdCheck.cpp`, Gefechte/Mehrspieler): Die Schleife prüft immer nur den ersten CD-Pfad (`0x7CBC50` ist eigentlich eine Tabelle von Pfaden, `0x7CBC68` deren Anzahl). Gefunden in einem offenen PR bei Reborn (SadPencil, Okt. 2026). Nur reparieren, falls das Spiel trotz Installation nach der CD fragt.
- Einmal hat sich der AMD-Treiber zurückgesetzt („D3D11: Removing Device“), mit Zoom 1,25. Beim Wiederholen trat es nicht auf, vermutlich Zufall.
- Fehlende Texturen und Modelle im Log (`MISSING UNIT FILE … HK_Wall` usw.) stammen aus dem Original und sind harmlos.
- Die EXE ist nicht signiert. SmartScreen-Hinweis: „Weitere Informationen → Trotzdem ausführen“. Das wurde bewusst so entschieden.
- Ältere Schrift-Archive können sich im data-Ordner ansammeln (pro Font-Build eine neue Nummer). Das ist harmlos, ein Aufräumen wäre aber schön.
- Detours 4.0.1 ist alt, aber stabil. Der CI-Runner `windows-2022` muss irgendwann auf `windows-2025` umziehen.

## Release-Ablauf
1. Versionsnummer in `EmperorLauncher/EmperorLauncher.cpp` („Emperor Spice vX.Y“) und `package.ps1` (`$Version`) anpassen. Die CI prüft, ob beide gleich sind.
2. PR mergen, danach den Build auf `main` abwarten.
3. Aus dem Artifact `EmperorSpice-ci` die Datei `EmperorSpice-vci.zip` in `EmperorSpice-vX.Y.zip` umbenennen.
4. Das GitHub-Release mit Tag `vX.Y` legt **der Projektinhaber selbst an**: Text, ZIP, „latest“. `RELEASE-NOTES-TEMPLATE.md` dient als Vorlage.
- `thirdparty-v1` ist ein Release, das nur dgVoodoo2_87_6.zip und ReShade_Setup_6.8.0.exe für den Build enthält. Neue Versionen kommen als `thirdparty-v2` mit neuen SHA256-Werten in `fetch-graphics.ps1`.
