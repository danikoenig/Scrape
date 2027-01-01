#!/usr/bin/env python3
"""Erstellt das Scrape-Manual als PDF (Englisch und Deutsch).

Aufruf:  python3 tools/manual/make_manual.py <version> <screenshot.png> <ausgabeordner>
"""
import sys
from reportlab.lib.pagesizes import A4
from reportlab.lib import colors
from reportlab.lib.units import mm
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table,
                                TableStyle, Image, PageBreak, KeepTogether)
from reportlab.platypus.doctemplate import NextPageTemplate

ORANGE = colors.HexColor("#ff7a2f")
AMBER = colors.HexColor("#ffb347")
DARK = colors.HexColor("#17181c")
CARD = colors.HexColor("#f3f3f5")
TEXT = colors.HexColor("#1d1f24")
DIM = colors.HexColor("#6b707a")
SEC = {
    "rec": colors.HexColor("#ff4d5e"),
    "wave": colors.HexColor("#ff7a2f"),
    "slice": colors.HexColor("#1fb3c8"),
    "play": colors.HexColor("#e0b000"),
    "head": colors.HexColor("#7f8bd0"),
    "knob": colors.HexColor("#ff7a2f"),
    "amp": colors.HexColor("#e0b000"),
    "pitch": colors.HexColor("#1fb3c8"),
}

H1 = ParagraphStyle("h1", fontName="Helvetica-Bold", fontSize=17, leading=21, textColor=TEXT, spaceBefore=6, spaceAfter=8)
H2 = ParagraphStyle("h2", fontName="Helvetica-Bold", fontSize=12.5, leading=16, textColor=TEXT, spaceBefore=10, spaceAfter=5)
BODY = ParagraphStyle("body", fontName="Helvetica", fontSize=10, leading=14.2, textColor=TEXT, spaceAfter=5)
SMALL = ParagraphStyle("small", parent=BODY, fontSize=9, leading=12.5, textColor=DIM)
CELL = ParagraphStyle("cell", parent=BODY, fontSize=9.2, leading=12.4, spaceAfter=0)
CELLB = ParagraphStyle("cellb", parent=CELL, fontName="Helvetica-Bold")
BULLET = ParagraphStyle("bullet", parent=BODY, leftIndent=12, bulletIndent=2, spaceAfter=3)

T = {
"en": {
 "subtitle": "Sampler with a built-in browser",
 "kind": "Instrument for macOS (Apple Silicon)  ·  VST3, Audio Unit and CLAP",
 "by": "by Dani Koenig",
 "page": "Page",
 "intro": ("Scrape is a sampler with a browser inside. Open a page, press REC while the sound you want plays, trim the take, "
           "then play it from your keyboard: chromatically, as a loop, or cut into slices. Drag the result out as a 24-bit WAV "
           "into your DAW or Finder. It is made for fast sampling: from the idea to a playable sample in a few seconds."),
 "legal": "You are responsible for what you record and use. Make sure you have the right to sample the material.",
 "steps_h": "How it works",
 "steps": [
   ("1  Browse", "Open a page in the built-in browser (any URL). Start the sound you want."),
   ("2  Record", "Press REC. Press it again to stop: the take appears in the editor and the page is paused."),
   ("3  Trim", "Drag the S and E markers around the part you want. Zoom in for precision. TRIM cuts it for good."),
   ("4  Play", "Play the sample from MIDI: chromatic (root key = original pitch), as a loop, or in slice mode."),
   ("5  Drag out", "Drag the DRAG SAMPLE pill into a DAW track or Finder to get the trimmed part as a 24-bit WAV."),
 ],
 "controls": "Controls",
 "secs": [
  ("rec", "RECORD", [
    ("REC", "Starts and stops the recording (up to 120 s). After stopping, the browser page is paused so you can work on the take."),
    ("Source menu", "Where the sound comes from. <b>Browser sound (direct)</b>: the sound of the built-in browser. <b>Audio inputs</b>: any input channel pair of your audio interface, e.g. a loopback. See the page <i>Recording other apps</i>."),
    ("Status / level", "Shows what is being recorded and the level. If nothing arrives, the status line tells you what to check."),
    ("CLEAR", "Removes the sample and starts over. The recorded WAV stays in ~/Music/Scrape."),
    ("TRIM", "Cuts the sample to the part between S and E for good. Saves a new WAV, the original stays."),
  ]),
  ("wave", "WAVEFORM", [
    ("S / E markers", "Start and end of the sample. Drag them. They snap to the nearest rising zero crossing so cuts and loops do not click. Hold <b>Shift</b> to place them freely."),
    ("Zoom", "<b>Command + mouse wheel</b> zooms at the mouse position (pinch on a trackpad works too), down to a few milliseconds. Zoomed far in, you see the single sample values."),
    ("Scroll", "While zoomed, the normal wheel or a sideways swipe moves the view. The small bar at the bottom shows where you are: drag it to scroll."),
    ("Double-click", "Shows the whole sample again. When not zoomed, it resets the trim. While zoomed, <b>Alt + double-click</b> resets the trim."),
  ]),
  ("slice", "SLICE MODE", [
    ("SLICE", "Cuts the trimmed part into slices and plays one slice per key, starting on C1 (like Ableton Simpler, other keys: menu top right). Slices play at their original pitch."),
    ("SENS", "Transient sensitivity (0 to 99, like ReCycle). Higher = more slices."),
    ("Markers", "Click a slice to select and hear it. Click a marker triangle to hide or show that slice boundary."),
    ("KEYS &lt; &gt;", "Moves the first slice to another key. The range is shown next to it."),
    ("DRAG SLICE", "Drags the selected slice as one WAV. With no slice selected, it drags all slices as single files (Name_01.wav, Name_02.wav ...)."),
  ]),
  ("play", "PLAY AND EXPORT", [
    ("DRAG SAMPLE", "Drag the trimmed sample as a 24-bit WAV into your DAW or Finder. A click shows the file in Finder. Files go to ~/Music/Scrape/Export."),
    ("NORMALIZE", "Normalises the dragged WAV to -1 dB. Off: keeps the recorded level."),
    ("PLAY", "Plays the sample at its original pitch (in slice mode: the selected slice). With LOOP on, a second click stops it."),
    ("REVERSE", "Plays the trimmed part backwards."),
    ("LOOP", "Repeats the trimmed part while the key is held. Not used in slice mode. Note-off always ends the loop."),
    ("Space bar", "Starts and stops the preview. Click into the plugin window once so it gets the keyboard focus (depends on the host)."),
  ]),
  ("head", "HEADER", [
    ("ROOT", "The key that plays the sample at its original pitch (default C3). Click to pick a note and an octave, to let Scrape <b>detect the pitch</b>, or to reset to C3."),
    ("BROWSER", "Shows or hides the built-in browser. Hidden: the page is paused and the plugin uses the full width. The state is saved with the project."),
    ("SLICE", "Slice mode on / off (see above)."),
    ("MONO / POLY", "Mono: a new key chokes the previous one. Poly: keys ring out together."),
    ("CHROMATIC", "On: the pitch follows the MIDI key. Off: every key plays the sample at the same pitch."),
    ("Menu (three lines)", "<b>Theme</b>: Init, Light Gray, Dark, Colorblind. <b>Keyboard range</b>: the key of slice 1, for example C3 for a small keyboard. <b>Learn</b> takes the next key you play. <b>Start new instances on</b> keeps the setting for new instances, also in Keeper, CHOP, Chopper and Repetitor. <b>INIT</b>: sample, slices and all knobs back to start, your recordings stay on disk."),
  ]),
  ("knob", "PLAYBACK", [
    ("Start / Length", "Start point and length inside the trimmed part (in %). Handy for playing a smaller piece without cutting."),
    ("Transpose", "Pitch shift in semitones."),
    ("Velocity", "How much MIDI velocity changes the level. 0 % = always the same, 100 % = fully velocity controlled."),
    ("Gain", "Output level in dB."),
  ]),
  ("amp", "AMP", [
    ("Attack", "Fade-in time."),
    ("Hold", "How long the sample stays at full level before Decay starts. Works only when Decay is set."),
    ("Decay", "Fade-out time. <b>Off</b> = the sample plays to the end of the trimmed part."),
    ("Release", "Fade-out after you let go of the key. <b>Off</b> = one-shot: the sample plays to the end even after you let go. Decay Off and Release Off together make a one-shot."),
  ]),
  ("pitch", "PITCH + TONE", [
    ("Pitch Amt / Decay", "A pitch envelope: starts Pitch Amt semitones away and glides back to the note within Pitch Decay (1 to 2000 ms). Good for kicks and zaps."),
    ("Tone", "Tilt of the sound: left darker, right brighter."),
    ("Low Cut / High Cut", "Filters at both ends. Off at the outer positions."),
  ]),
 ],
 "perm_h": "Before the first recording: allow your DAW",
 "perm_text": "macOS only lets Scrape record the browser sound if your DAW has the permission for system audio. It usually does not ask, the recording just stays silent. You do this once per DAW:",
 "perm_steps": [
   "Open System Settings &gt; Privacy &amp; Security &gt; <b>Screen &amp; System Audio Recording</b>.",
   "Under <b>System Audio Recording Only</b>, click + and add your DAW (Ableton Live, Bitwig Studio ...). Switch it on.",
   "Quit the DAW completely and start it again.",
 ],
 "perm_note": "If a recording stays silent, Scrape shows these steps and a button that opens the settings.",
 "rec_h": "Recording other apps (Spotify, Safari, Chrome ...)",
 "rec_text": ("The built-in browser cannot sign in to most services (YouTube, Netflix and others block sign-in in embedded browsers), "
              "and copy protected video services play no sound into it. To sample other programs, send their sound to an audio input and record from there:"),
 "rec_steps": [
   "Use a loopback of your audio interface or a virtual audio device that routes the output of an app to an input channel pair.",
   "Click the BROWSER button in the header to hide the built-in browser (it is paused).",
   "Choose the input channel pair in the source menu. Play the sound in the other program, then press REC.",
 ],
 "good": "Good to know",
 "good_rows": [
   "Recordings are saved in ~/Music/Scrape. Dragged WAV files go to ~/Music/Scrape/Export.",
   "Recording the browser sound needs macOS 14.2 or newer.",
   "The window opens at 1280 x 780. Drag the bottom right corner to make it bigger (it cannot get smaller, so the knobs stay a good size). The size is saved with the project.",
   "The browser opens freesound.org by default. The last page you visited is restored with the project.",
   "All parameters can be automated in the DAW. Your sample, trim, slices and settings are saved with the project.",
 ],
 "install": "Install",
 "install_text": ("Download <b>Scrape-Installer.pkg</b> from github.com/danikoenig/Scrape/releases and double-click it. "
                  "The installer puts Scrape in the VST3, Components and CLAP folders. "
                  "Restart the DAW and rescan the plugins. Scrape is an instrument. To remove everything, use Scrape-Uninstaller.pkg. "
                  "Requirements: Apple Silicon Mac (M1 or newer), macOS 11 or newer."),
},
"de": {
 "subtitle": "Sampler mit eingebautem Browser",
 "kind": "Instrument für macOS (Apple Silicon)  ·  VST3, Audio Unit und CLAP",
 "by": "von Dani Koenig",
 "page": "Seite",
 "intro": ("Scrape ist ein Sampler mit einem Browser darin. Seite öffnen, REC drücken, während der gewünschte Sound läuft, die Aufnahme trimmen "
           "und dann mit der Tastatur spielen: chromatisch, als Loop oder in Slices geschnitten. Das Ergebnis ziehst du als 24-Bit-WAV "
           "in die DAW oder den Finder. Gebaut für schnelles Sampeln: von der Idee zum spielbaren Sample in wenigen Sekunden."),
 "legal": "Du bist selbst dafür verantwortlich, was du aufnimmst und verwendest. Stelle sicher, dass du das Material sampeln darfst.",
 "steps_h": "So funktioniert es",
 "steps": [
   ("1  Surfen", "Im eingebauten Browser eine Seite öffnen (beliebige URL). Den gewünschten Sound starten."),
   ("2  Aufnehmen", "REC drücken. Nochmal drücken zum Stoppen: die Aufnahme erscheint im Editor und die Seite wird pausiert."),
   ("3  Trimmen", "Die Marker S und E um den gewünschten Teil ziehen. Zum genauen Setzen hineinzoomen. TRIM schneidet dauerhaft."),
   ("4  Spielen", "Das Sample per MIDI spielen: chromatisch (Root-Taste = Originaltonhöhe), als Loop oder im Slice-Modus."),
   ("5  Herausziehen", "Die Fläche DRAG SAMPLE in eine DAW-Spur oder den Finder ziehen: der getrimmte Teil als 24-Bit-WAV."),
 ],
 "controls": "Bedienelemente",
 "secs": [
  ("rec", "AUFNAHME", [
    ("REC", "Startet und stoppt die Aufnahme (bis 120 s). Nach dem Stopp wird die Browser-Seite pausiert, damit du die Aufnahme bearbeiten kannst."),
    ("Quellen-Menü", "Woher der Ton kommt. <b>Browser sound (direct)</b>: der Ton des eingebauten Browsers. <b>Audio-Eingänge</b>: jedes Eingangs-Kanalpaar deines Audio-Interfaces, z. B. ein Loopback. Siehe Seite <i>Andere Programme aufnehmen</i>."),
    ("Status / Pegel", "Zeigt, was aufgenommen wird, und den Pegel. Kommt nichts an, sagt die Statuszeile, was du prüfen kannst."),
    ("CLEAR", "Entfernt das Sample und beginnt neu. Die aufgenommene WAV bleibt in ~/Music/Scrape."),
    ("TRIM", "Schneidet das Sample dauerhaft auf den Teil zwischen S und E. Speichert eine neue WAV, das Original bleibt."),
  ]),
  ("wave", "WELLENFORM", [
    ("Marker S / E", "Anfang und Ende des Samples. Ziehen. Sie rasten am nächsten steigenden Nulldurchgang ein, damit Schnitte und Loops nicht klicken. Mit <b>Shift</b> setzt du sie frei."),
    ("Zoom", "<b>Command + Mausrad</b> zoomt an der Mausposition (auf dem Trackpad geht auch Pinch), bis auf wenige Millisekunden. Stark gezoomt siehst du die einzelnen Sample-Werte."),
    ("Scrollen", "Beim Zoomen verschiebt das normale Rad oder seitliches Wischen den Ausschnitt. Die kleine Leiste unten zeigt, wo du bist: zum Scrollen ziehen."),
    ("Doppelklick", "Zeigt wieder das ganze Sample. Ohne Zoom setzt er den Trim zurück. Beim Zoomen setzt <b>Alt + Doppelklick</b> den Trim zurück."),
  ]),
  ("slice", "SLICE-MODUS", [
    ("SLICE", "Schneidet den getrimmten Teil in Slices und spielt einen Slice pro Taste, ab C1 (wie Ableton Simpler). Slices spielen in der Originaltonhöhe."),
    ("SENS", "Transienten-Empfindlichkeit (0 bis 99, wie bei ReCycle). Höher = mehr Slices."),
    ("Marker", "Auf einen Slice klicken wählt ihn aus und spielt ihn. Ein Klick auf das Marker-Dreieck blendet diese Schnittstelle aus oder ein."),
    ("KEYS &lt; &gt;", "Verschiebt den ersten Slice auf eine andere Taste. Der Bereich steht daneben."),
    ("DRAG SLICE", "Zieht den gewählten Slice als eine WAV. Ist keiner gewählt, werden alle Slices als einzelne Dateien gezogen (Name_01.wav, Name_02.wav ...)."),
  ]),
  ("play", "ABSPIELEN UND EXPORT", [
    ("DRAG SAMPLE", "Zieht das getrimmte Sample als 24-Bit-WAV in die DAW oder den Finder. Ein Klick zeigt die Datei im Finder. Dateien landen in ~/Music/Scrape/Export."),
    ("NORMALIZE", "Normalisiert die gezogene WAV auf -1 dB. Aus: der aufgenommene Pegel bleibt."),
    ("PLAY", "Spielt das Sample in der Originaltonhöhe (im Slice-Modus: den gewählten Slice). Mit LOOP an stoppt ein zweiter Klick."),
    ("REVERSE", "Spielt den getrimmten Teil rückwärts."),
    ("LOOP", "Wiederholt den getrimmten Teil, solange die Taste gehalten wird. Nicht im Slice-Modus. Note-Off beendet den Loop immer."),
    ("Leertaste", "Startet und stoppt die Vorschau. Einmal ins Plugin-Fenster klicken, damit es die Tastatur bekommt (hängt vom Host ab)."),
  ]),
  ("head", "KOPFZEILE", [
    ("ROOT", "Die Taste, die das Sample in der Originaltonhöhe spielt (Standard C3). Klicken, um Note und Oktave zu wählen, die <b>Tonhöhe erkennen</b> zu lassen oder auf C3 zurückzusetzen."),
    ("BROWSER", "Blendet den eingebauten Browser ein oder aus. Ausgeblendet: die Seite wird pausiert und das Plugin nutzt die volle Breite. Der Zustand wird mit dem Projekt gespeichert."),
    ("SLICE", "Slice-Modus an / aus (siehe oben)."),
    ("MONO / POLY", "Mono: eine neue Taste würgt die vorherige ab. Poly: Tasten klingen zusammen aus."),
    ("CHROMATIC", "An: die Tonhöhe folgt der MIDI-Taste. Aus: jede Taste spielt das Sample in derselben Tonhöhe."),
    ("Menü (drei Striche)", "<b>Theme</b>: Init, Light Gray, Dark, Colorblind. <b>Keyboard range</b>: die Taste von Slice 1, zum Beispiel C3 für ein kleines Keyboard. <b>Learn</b> übernimmt die nächste gespielte Taste. <b>Start new instances on</b> merkt sich die Einstellung für neue Instanzen, auch in Keeper, CHOP, Chopper und Repetitor. <b>INIT</b>: Sample, Slices und alle Regler zurück auf Anfang, deine Aufnahmen bleiben auf der Platte."),
  ]),
  ("knob", "PLAYBACK", [
    ("Start / Length", "Startpunkt und Länge innerhalb des getrimmten Teils (in %). Praktisch, um ein kleineres Stück zu spielen, ohne zu schneiden."),
    ("Transpose", "Tonhöhenverschiebung in Halbtönen."),
    ("Velocity", "Wie stark die MIDI-Velocity die Lautstärke verändert. 0 % = immer gleich, 100 % = voll von der Velocity gesteuert."),
    ("Gain", "Ausgangspegel in dB."),
  ]),
  ("amp", "AMP", [
    ("Attack", "Einblendzeit."),
    ("Hold", "Wie lange das Sample auf vollem Pegel bleibt, bevor Decay beginnt. Wirkt nur, wenn Decay gesetzt ist."),
    ("Decay", "Ausblendzeit. <b>Off</b> = das Sample spielt bis zum Ende des getrimmten Teils."),
    ("Release", "Ausblenden, nachdem du die Taste loslässt. <b>Off</b> = One-Shot: das Sample spielt bis zum Ende, auch wenn du loslässt. Decay Off und Release Off zusammen ergeben einen One-Shot."),
  ]),
  ("pitch", "PITCH + TONE", [
    ("Pitch Amt / Decay", "Eine Pitch-Hüllkurve: beginnt Pitch Amt Halbtöne entfernt und gleitet innerhalb von Pitch Decay (1 bis 2000 ms) zur Note zurück. Gut für Kicks und Zaps."),
    ("Tone", "Klangneigung: links dunkler, rechts heller."),
    ("Low Cut / High Cut", "Filter an beiden Enden. An den äusseren Positionen aus."),
  ]),
 ],
 "perm_h": "Vor der ersten Aufnahme: DAW erlauben",
 "perm_text": "macOS lässt Scrape den Browser-Ton nur aufnehmen, wenn deine DAW die Erlaubnis für Systemaudio hat. Meistens fragt macOS nicht danach, die Aufnahme bleibt einfach still. Das machst du einmal pro DAW:",
 "perm_steps": [
   "Öffne Systemeinstellungen &gt; Datenschutz &amp; Sicherheit &gt; <b>Aufnahme von Bildschirm &amp; Systemaudio</b>.",
   "Klicke bei <b>Nur Aufnahme von Systemaudio</b> auf + und füge deine DAW hinzu (Ableton Live, Bitwig Studio ...). Schalte sie ein.",
   "Beende die DAW ganz und starte sie neu.",
 ],
 "perm_note": "Bleibt eine Aufnahme still, zeigt Scrape diese Schritte und einen Button, der die Einstellungen öffnet.",
 "rec_h": "Andere Programme aufnehmen (Spotify, Safari, Chrome ...)",
 "rec_text": ("Im eingebauten Browser kannst du dich bei den meisten Diensten nicht anmelden (YouTube, Netflix und andere blockieren die Anmeldung in eingebetteten Browsern), "
              "und kopiergeschützte Videodienste spielen dort keinen Ton. Um andere Programme zu sampeln, schickst du ihren Ton auf einen Audio-Eingang und nimmst dort auf:"),
 "rec_steps": [
   "Nutze einen Loopback deines Audio-Interfaces oder ein virtuelles Audiogerät, das den Ausgang einer App auf ein Eingangs-Kanalpaar legt.",
   "Klicke in der Kopfzeile auf BROWSER, um den eingebauten Browser auszublenden (er wird pausiert).",
   "Wähle das Eingangs-Kanalpaar im Quellen-Menü. Spiele den Sound im anderen Programm ab und drücke REC.",
 ],
 "good": "Gut zu wissen",
 "good_rows": [
   "Aufnahmen werden in ~/Music/Scrape gespeichert. Gezogene WAV-Dateien landen in ~/Music/Scrape/Export.",
   "Die Aufnahme des Browser-Tons braucht macOS 14.2 oder neuer.",
   "Das Fenster öffnet mit 1280 x 780. Ziehe die untere rechte Ecke, um es grösser zu machen (kleiner geht nicht, damit die Knöpfe gut greifbar bleiben). Die Grösse wird mit dem Projekt gespeichert.",
   "Der Browser öffnet standardmässig freesound.org. Die zuletzt besuchte Seite wird mit dem Projekt wiederhergestellt.",
   "Alle Parameter lassen sich in der DAW automatisieren. Sample, Trim, Slices und Einstellungen werden mit dem Projekt gespeichert.",
 ],
 "install": "Installation",
 "install_text": ("<b>Scrape-Installer.pkg</b> von github.com/danikoenig/Scrape/releases laden und doppelklicken. "
                  "Der Installer legt Scrape in die Ordner VST3, Components und CLAP. "
                  "DAW neu starten und Plugins neu scannen. Scrape ist ein Instrument. Zum Entfernen Scrape-Uninstaller.pkg benutzen. "
                  "Voraussetzungen: Mac mit Apple Silicon (M1 oder neuer), macOS 11 oder neuer."),
},
}


def build(lang, version, shot, out):
    t = T[lang]
    W, H = A4
    M = 18 * mm

    def first_page(c, d):
        c.saveState()
        c.setFillColor(DARK)
        c.rect(0, H - 62 * mm, W, 62 * mm, stroke=0, fill=1)
        c.setFillColor(ORANGE)
        c.setFont("Helvetica-Bold", 34)
        c.drawString(M, H - 30 * mm, "SCRAPE")
        c.setFillColor(colors.white)
        c.setFont("Helvetica", 13)
        c.drawString(M, H - 39 * mm, t["subtitle"])
        c.setFillColor(colors.HexColor("#9a9fa8"))
        c.setFont("Helvetica", 9.5)
        c.drawString(M, H - 46 * mm, t["kind"])
        c.drawString(M, H - 51.5 * mm, t["by"] + "  ·  v" + version + "  ·  github.com/danikoenig/Scrape")
        c.setFillColor(AMBER)
        c.rect(0, H - 62 * mm, W, 1.2 * mm, stroke=0, fill=1)
        footer(c, d)
        c.restoreState()

    def later_page(c, d):
        c.saveState()
        c.setFillColor(DARK)
        c.rect(0, H - 13 * mm, W, 13 * mm, stroke=0, fill=1)
        c.setFillColor(ORANGE)
        c.setFont("Helvetica-Bold", 11)
        c.drawString(M, H - 8.5 * mm, "SCRAPE")
        c.setFillColor(colors.HexColor("#9a9fa8"))
        c.setFont("Helvetica", 8.5)
        c.drawRightString(W - M, H - 8.5 * mm, "Manual v" + version)
        footer(c, d)
        c.restoreState()

    def footer(c, d):
        c.setFillColor(DIM)
        c.setFont("Helvetica", 8)
        c.drawString(M, 10 * mm, "Scrape v" + version + "  ·  Dani Koenig")
        c.drawRightString(W - M, 10 * mm, "%s %d" % (t["page"], d.page))

    doc = BaseDocTemplate(out, pagesize=A4, leftMargin=M, rightMargin=M, topMargin=20 * mm, bottomMargin=18 * mm,
                          title="Scrape Manual", author="Dani Koenig")
    fw = W - 2 * M
    doc.addPageTemplates([
        PageTemplate("first", [Frame(M, 18 * mm, fw, H - 62 * mm - 26 * mm, id="f1")], onPage=first_page),
        PageTemplate("later", [Frame(M, 18 * mm, fw, H - 13 * mm - 26 * mm, id="f2")], onPage=later_page),
    ])

    s = [NextPageTemplate("later")]
    s.append(Paragraph(t["intro"], BODY))
    s.append(Paragraph(t["legal"], SMALL))
    s.append(Spacer(1, 4))

    img = Image(shot)
    ratio = img.imageHeight / float(img.imageWidth)
    img.drawWidth = fw * 0.9
    img.drawHeight = fw * 0.9 * ratio
    s.append(img)
    s.append(Spacer(1, 6))

    s.append(Paragraph(t["steps_h"], H2))
    s.append(kv_table(t["steps"], fw, ORANGE))

    s.append(PageBreak())
    s.append(Paragraph(t["controls"], H1))
    for key, title, rows in t["secs"]:
        s.append(KeepTogether([section_title(title, SEC[key], fw), Spacer(1, 3), kv_table(rows, fw, SEC[key]), Spacer(1, 8)]))

    s.append(Paragraph(t["perm_h"], H1))
    s.append(Paragraph(t["perm_text"], BODY))
    for i, r in enumerate(t["perm_steps"], 1):
        s.append(Paragraph(r, BULLET, bulletText="%d." % i))
    s.append(Paragraph(t["perm_note"], BODY))
    s.append(Paragraph(t["rec_h"], H1))
    s.append(Paragraph(t["rec_text"], BODY))
    for i, r in enumerate(t["rec_steps"], 1):
        s.append(Paragraph(r, BULLET, bulletText="%d." % i))
    s.append(Paragraph(t["good"], H2))
    for r in t["good_rows"]:
        s.append(Paragraph(r, BULLET, bulletText="•"))
    s.append(Paragraph(t["install"], H2))
    s.append(Paragraph(t["install_text"], BODY))

    doc.build(s)


def section_title(title, col, fw):
    tb = Table([[Paragraph('<font color="white"><b>%s</b></font>' % title, CELL)]], colWidths=[fw])
    tb.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), col),
                            ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
                            ("LEFTPADDING", (0, 0), (-1, -1), 8)]))
    return tb


def kv_table(rows, fw, col):
    data = [[Paragraph(k, CELLB), Paragraph(v, CELL)] for k, v in rows]
    tb = Table(data, colWidths=[38 * mm, fw - 38 * mm])
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"),
             ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
             ("LINEBELOW", (0, 0), (-1, -1), 0.4, colors.HexColor("#dddde2")),
             ("LINEBEFORE", (0, 0), (0, -1), 2, col)]
    tb.setStyle(TableStyle(style))
    return tb


if __name__ == "__main__":
    version, shot, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    build("en", version, shot, outdir + "/Scrape-Manual-EN.pdf")
    build("de", version, shot, outdir + "/Scrape-Manual-DE.pdf")
    print("ok")
