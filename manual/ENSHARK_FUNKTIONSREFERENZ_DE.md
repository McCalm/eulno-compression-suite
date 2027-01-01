
# Release v2.2.0-beta: enshark — Intelligentes, KI-gesteuertes Packprogramm für verlustfreie Datenkompression (`.esk`)

**Funktionsreferenz & Benutzerhandbuch (Functional Reference & User Guide)**

* **Software-Stand:** `enshark` Engine & CLI Suite `v2.2.0-beta` (`.esk`)
* **Standardisierung:** Konform zu IETF Internet-Draft `draft-enshark-esk-00` (ersetzt `draft-heilos-eulno-elp8-00`)
* **Autor & Projektleitung:** Robin Heilos (McCalm)
* **Projekt-Portale:** https://enshark.org | Hugging Face | GitHub
* **Lizenz:** GNU Affero General Public License v3.0 (`GNU AGPLv3`) / Kommerzielle Enterprise-Lizenz
* **Dokumentenstatus:** Deutsche Referenzfassung (Stand: Dezember 2026 · Release `v2.2.0-beta` · `SBW2 v4`)

---

## KAPITEL 1: DAS FUNDAMENT – VERLUSTFREIHEIT & DIE 256-STUNDEN-UHR

### 1.1 Das Bild im Kopf: Warum Computer auf einer Uhr rechnen müssen

Stell dir vor, du öffnest eine digitale Datei auf deinem Computer – ein gestochen scharfes Urlaubsfoto, deinen Lieblingssong, ein wichtiges Vertragsdokument oder ein modernes KI-Modell. Für unsere Augen und Ohren sind das Farben, Melodien und Sätze. Doch für den Prozessor im Inneren deines Rechners existiert all das nicht. Für ihn besteht jede Datei der Welt aus einer einzigen, scheinbar endlos langen Perlenkette winziger Bausteine: den sogenannten Bytes.

Was aber steckt hinter einem einzigen Byte? Stell dir eine kleine Schalttafel mit genau acht Lichtschaltern nebeneinander vor – das sind 8 Bits. Jeder einzelne Schalter kennt nur zwei Zustände: AUS (`0`) oder AN (`1`). Wenn du systematisch alle möglichen Schalterstellungen durchprobierst, kommst du auf exakt 256 verschiedene Kombinationen (von „alle acht Schalter AUS“ bis „alle acht Schalter AN“). Deshalb ist jedes Byte in einer Datei nichts anderes als eine saubere, ganz normale Zahl zwischen `0` und `255`. Nicht mehr und nicht weniger.

![Abbildung 1](images/abb_01.png)

*Abbildung 1A: Von der Datei zur Zahl – Jedes Byte entspricht einer 8-Bit-Schalttafel mit genau 256 möglichen Schalterstellungen (0 bis 255).*

Hier lauert nun eine tückische Falle vieler herkömmlicher Rechenmethoden: Sie verlassen die sichere Welt der ganzen Zahlen und rechnen stattdessen mit Kommazahlen – zum Beispiel mit der berühmten Kreiszahl π (Pi ≈ 3,14159265…) oder mit periodischen Brüchen wie 1/3 (= 0,333333…). Solche Zahlen besitzen unendlich viele Nachkommastellen und hören niemals auf. Da der Speicher eines Computers aber begrenzt ist, muss er solche unendlichen Zahlen irgendwann brutal abschneiden und runden. Das ist wie beim ständigen Umrechnen von Währungen, bei dem durch Auf- und Abrunden plötzlich ein Cent im Nichts verschwindet. Was bei einem Foto vielleicht nur als winziger Farbschatten auffällt, wäre bei einer komprimierten Datei oder einem Programmcode der sofortige Totalschaden: Ein einziges durch Rundung gekipptes Bit reicht aus, und eine Software stürzt ab oder dein gesamtes Archiv lässt sich nie wieder öffnen.

![Abbildung 2](images/abb_02.png)

*Abbildung 1B: Der Rundungs-Kollaps vs. Exakte Ganzzahl-Welt – Während Kommazahlen (wie π) am Speicherrand abgeschnitten werden und Bits kippen lassen, arbeitet **enshark**  ausschließlich mit exakten ganzen Zahlen von `0` bis `255`.*

Genau hier setzt **enshark**  mit zwei eisernen Grundgesetzen an:

- **1. Keine Kommazahlen, niemals!**
  Im gesamten Rechenwerk von **enshark** gibt es keine einzige Kommazahl. Alles – wirklich jeder einzelne Rechenschritt beim Packen und Entpacken – wird ausschließlich mit exakten ganzen Zahlen durchgeführt. Wo nicht gerundet wird, kann auch kein Fehler entstehen.

- **2. Rechnen auf dem Zifferblatt (Die 256-Stunden-Uhr):**
  Wenn man ganze Zahlen zusammenzählt oder voneinander abzieht, taucht schnell ein neues Problem auf: Was passiert, wenn man bei `254` steht und `3` dazuzählt? Das Ergebnis wäre `257` – aber die Zahl `257` passt nicht mehr in ein Byte (das ja bei `255` endet)! Und was passiert, wenn man von der Zahl `1` die Zahl `254` abzieht? Dann landet man bei `−253` – einer riesigen negativen Zahl.

  **enshark** löst das mit einem genialen Trick aus der Zahlentheorie: Statt auf einem unendlichen Zahlenstrahl zu rechnen, legt **enshark** alle Zahlen auf das Zifferblatt einer runden Uhr mit 256 Stunden (von `0` bis `255`).

  - **Der Hinweg (Packen):** Stell dir vor, ein Pixel in einem Bild hat den Helligkeitswert `254` und der Pixel direkt daneben hat den Wert `1`. Statt den riesigen Sprung von `254` nach `1` als „−253“ zu speichern, schaut **enshark** auf die Uhr: Von `254` über die `255` und die `0` bis zur `1` sind es nur `3` winzige Schritte vorwärts (`+3`)! **enshark** merkt sich also nur die kleine Zahl `+3`.
  - **Der Rückweg (Entpacken):** Wenn der Entpacker später die Datei wiederherstellt, liest er den ersten Pixel (`254`) und den gespeicherten Schritt (`+3`). Auf der 256-Stunden-Uhr geht er von `254` einfach `3` Schritte weiter: `255 → 0 → 1`. Und schon steht exakt wieder die `1` da!

![Abbildung 3](images/abb_03.png)

*Abbildung 1C: Die 256-Stunden-Uhr (ℤ/256ℤ) in Aktion – Der Zeiger wandert bei `254` um genau `3` Schritte über die `255` und die `0` hinweg bis zur `1` (Hinweg `+3`) und findet beim Entpacken wieder bitgenau zurück. Sprünge über die Grenze zwischen `255` und `0` bleiben ohne Überlauf und Rundungsfehler vollständig umkehrbar.*

Weil jeder Weg auf dieser Uhr absolut eindeutig hin und wieder zurückgegangen werden kann, verhält sich **enshark** wie ein perfektes Puzzle: Jedes Teil der Originaldatei wird eindeutig auf ein Teil im Archiv abgebildet – und beim Entpacken wieder millimetergenau an seinen ursprünglichen Platz zurückgelegt.

![Abbildung 4](images/abb_04.png)

*Abbildung 1D: Das perfekte Puzzle (Bijektion) & der SHA-512-Wächter – Jedes Byte findet über die Umkehrfunktion (Φ⁻¹) exakt seinen Ursprungsplatz, während der SHA-512-Fingerabdruck im Archiv-Kopf die 100-prozentige Bit-Identität überwacht.*

Damit du dich darauf blind verlassen kannst, erstellt **enshark** vor dem Packen zusätzlich einen unbestechlichen digitalen Fingerabdruck (`SHA-512`) deiner Originaldatei und legt ihn mit in den Tresor-Kopf des Archivs. Beim Entpacken prüft das Programm automatisch, ob die wiederhergestellte Datei exakt denselben Fingerabdruck besitzt. Stimmt auch nur ein einziges Bit nicht, schlägt **enshark** sofort Alarm.

### 1.2 Kurzfassung für die Fachwelt (Mathematische Notation & Strukturprinzipien)

Für Mathematiker, Physiker und Informatiker liegt die Eleganz von **enshark**  darin, dass Datenkompression nicht als heuristische Näherung, sondern als streng deterministisches, algebraisch geschlossenes System über diskreten Strukturen formuliert ist:

- **Bijektivität und strenge Informationserhaltung (Verlustfreiheit):**
  Sei Σ := {0, 1, …, 255} ≅ ℤ/256ℤ das Byte-Alphabet und Σ* die Menge aller endlichen Byte-Ströme (einschließlich der leeren Datei mit Länge |X| = 0). Der Codec definiert eine strikt bijektive Abbildung zwischen Σ* und der Bildmenge aller wohlgeformten ESK-Container-Archive A_ESK := Φ(Σ*) ⊂ Σ*:

  Φ : Σ* ↔ A_ESK

  Für jede zulässige Eingabedatei X ∈ Σ* existiert eine eindeutige, deterministische Umkehrabbildung Φ⁻¹ ohne Verlust des Gesamtinformationsgehalts (analog zu einem diskreten Erhaltungssatz):

  Φ⁻¹(Φ(X)) = X   ∀ X ∈ Σ*

- **Arithmetische Reinheit und striktes IEEE-754-Verbot:**
  Sämtliche Transformationen und Prädiktoren operieren ausschließlich auf den ganzen Zahlen (ℤ) sowie im endlichen, kommutativen Restklassenring modulo 256, dessen kanonisches Repräsentantensystem das Byte-Alphabet Σ bildet. Fließkomma-Operationen nach `IEEE 754` sind im gesamten Encoder- und Decoder-Pfad ausnahmslos ausgeschlossen. Damit eliminiert **enshark** jede Form von Rundungsrauschen, Auslöschung oder plattformabhängiger Nicht-Assoziativität. Jede Vorwärts-Differenz Δᵢ zweier Bytes xᵢ₋₁, xᵢ ∈ Σ lässt sich auf jeder CPU-Architektur bitidentisch invertieren:

  Hinrechnung (Residuum):   Δᵢ ≡ (xᵢ − xᵢ₋₁)  (mod 256)

  Rückrechnung (Inversion): xᵢ ≡ (xᵢ₋₁ + Δᵢ)  (mod 256)

- **Geodätische Ring-Differenz & Paritäts-ZigZag-Bijektion:**
  Auf dem diskreten Kreis ℤ/256ℤ besitzen zwei Bytes x₀, x₁ ∈ Σ stets zwei Verbindungswege. **enshark** wählt die kürzeste vorzeichenbehaftete Ring-Distanz (Geodäte) im symmetrischen Intervall um den Ruhepol `0`, wodurch künstliche Randsprünge am Überlaufpunkt (`255 ↔ 0`) vollständig vermieden werden:

  d_signed ≡ x₁ − x₀  (mod 256)   mit   d_signed ∈ [−128, +127]

  Anschließend überführt die paritätsbasierte Bijektion ζ_ring : [−128, +127] ↔ Σ diese vorzeichenbehafteten Distanzen wieder verlustfrei in vorzeichenlose Byte-Werte:

  ζ_ring(0)  = 0

  ζ_ring(+k) = 2k       (gerade Zahlen für positive Schritte k ∈ {1, …, 127})

  ζ_ring(−k) = 2k − 1   (ungerade Zahlen für negative Schritte k ∈ {1, …, 128})

  Durch diese Abbildung bleiben kleine lokale Änderungen ohne Überlauf dicht um den Nullpunkt konzentriert und erzeugen eine maximal komprimierbare Wahrscheinlichkeitsverteilung für die nachgelagerte Entropiekodierung.

- **Kryptografische Integritätsinvariante (`SHA-256` / `SHA-512`):**
  Um die mathematische Bijektivität auch gegen physische Speicherfehler oder Manipulationen abzusichern, berechnet der Encoder vor der Transformation den kryptografischen Hashwert H₀ der Quelldatei X und verankert ihn im Container-Header:

  H₀ = Hash(X) ∈ {0, 1}²⁵⁶ ∪ {0, 1}⁵¹²

  Beim Dekodieren berechnet der Decoder in linearer Zeit 𝒪(|X|) den Hashwert H₁ = Hash(Φ⁻¹(C)) über den rekonstruierten Datenstrom und prüft anschließend durch einen zeitkonstanten (𝒪(1)) Bit-Vergleich die Integritätsinvariante:

  H₁ = H₀

  Weicht auch nur ein einziges Bit vom Originalzustand ab, wird der Ausgabestrom sofort verworfen.

---

## KAPITEL 2: DAS 7-GANG-GETRIEBE (DER MDL-AUTO-ROUTER G0 BIS G6)

### 2.1 Das Bild im Kopf: Ein intelligentes Automatikgetriebe & die 32-KiB-Testfahrt

In der digitalen Welt existieren Tausende verschiedene Dateiformate. Doch wenn man sie durch die Brille der Mathematik betrachtet, lassen sich nahezu alle Daten auf vier grundlegende Struktur-Typen zurückführen – hier gezeigt an vier typischen Beispielen aus dem Alltag:

- **Wiederkehrende Zeichen- und Wortmuster:** Ein Textdokument, eine Konfigurationsdatei oder Programmcode besteht aus immer wieder auftauchenden Buchstaben, Befehlen und Wörtern.
- **Kontinuierliche Signale und sanfte Verläufe:** Eine unkomprimierte Musikdatei (`WAV`), ein Rohbild (`BMP`/`RAW`) oder eine Messreihe besteht aus weichen, auf- und abschwingenden Wellen ohne harte Sprünge.
- **Geordnete Tabellen und Zahlenmatrizen:** Ein KI-Modell oder eine Datenbank besteht aus Millionen fein abgestufter Zahlenwerte, die in festen Spalten und Ebenen organisiert sind.
- **Scheinbares Zufallsrauschen (maximale Entropie):** Ein bereits gepacktes `ZIP`-Archiv, ein `MP4`-Video oder eine verschlüsselte Datei besteht dagegen aus völlig durchmischten Bytes, in denen keine Muster mehr stecken.

![Abbildung 5](images/abb_05.png)

*Abbildung 2.1: Vier grundlegende Struktur-Typen digitaler Daten (Praxis-Beispiele auf dem Datenträger) – Warum **enshark** ein 7-Gang-Getriebe braucht: Wiederkehrende Zeichenmuster (z. B. Text & Code), weiche Signalverläufe (z. B. WAV-Musik & Rohbilder), geordnete Zahlenmatrizen (z. B. KI-Modelle & Datenbanken) und hoch-entropisches Rauschen (z. B. ZIP, MP4 & verschlüsselte Dateien).*

Ein einzelnes Werkzeug kann unmöglich für alle diese verschiedenen Welten gleichzeitig optimal sein. Ein Hammer ist perfekt für einen Nagel, aber völlig ungeeignet für eine Schraube.

Deshalb arbeitet **enshark** wie ein hochmodernes 7-Gang-Automatikgetriebe (Gänge `G0` bis `G6`). Bevor eine Datei gepackt wird, zerteilt **enshark** sie in handliche 1-MiB-Blöcke (jeweils `1.048.576 Bytes`). Für jeden einzelnen Block probiert das Getriebe die passenden Gänge aus und entscheidet sich am Ende knallhart nach einem einzigen Kriterium – dem sogenannten MDL-Prinzip (*Minimum Description Length*): Es gewinnt immer genau der Gang, der am Ende die wenigsten Bytes auf die Festplatte schreibt.

![Abbildung 6](images/abb_06.png)

*Abbildung 2.2: Von der Datei zum 1-MiB-Block & dem 7-Gang-Wettbewerb – **enshark** zerteilt jede Datei in handliche 1-MiB-Pakete (`1.048.576 Bytes`), schickt die Gänge `G0` bis `G6` ins Rennen und wählt nach dem MDL-Prinzip immer den kleinsten Ausgang für den Datenträger.*

Damit dieser Wettbewerb auch bei riesigen Dateien (wie einem 70-MB-Musikstück oder einem 2-GB-KI-Modell) blitzschnell abläuft, nutzt **enshark** zwei schlaue Abkürzungen:

- **1. Der Rausch-Detektor (Der sofortige Leerlauf):**
  Bevor überhaupt ein einziger Gang eingelegt wird, prüft ein mathematischer Schnelltest auf den ersten `16 KiB` eines Blocks, ob hier überhaupt noch ein Muster existiert. Dazu misst **enshark** nicht nur, wie bunt die Bytes gemischt sind, sondern zieht auch jedes Byte von seinem direkten Vorgänger ab. Erst wenn sowohl die Bytes selbst als auch ihre Abstände zueinander völlig chaotisch sind (wie beim Würfeln), erkennt **enshark** echtes Zufallsrauschen. In diesem Fall schaltet das Getriebe sofort in den Leerlauf (Gang `G0`) und kopiert den Block ohne Zeitverlust `1:1` durch. So ist mathematisch garantiert, dass eine bereits komprimierte Datei niemals künstlich aufgebläht wird.

![Abbildung 7](images/abb_07.png)

*Abbildung 2.3: Der 16-KiB-Rausch-Detektor (Schnell-Stichprobe) – **enshark** prüft die ersten `16.384 Bytes` (`1/64` eines 1-MiB-Blocks) doppelt auf Werte-Verteilung (`H₀`) und Nachbar-Abstände (`H₁`): Zeigen beide reines Zufallsrauschen wie beim Würfeln, schaltet das Getriebe sofort in den Leerlauf (Gang `G0`) und kopiert den Block `1:1` ohne Aufblähung.*

- **2. Die 32-KiB-Testfahrt (Split-Probe):**
  Die beiden besonders schnellen Basis-Gänge (Gang `G1` und Gang `G6`) laufen direkt über den gesamten 1-MiB-Block. Die vier aufwendigeren Spezial-Gänge (Gänge `G2` bis `G5`) machen dagegen zuerst eine kurze „Probefahrt“ auf einer 32-KiB-Teststrecke. Dabei nimmt **enshark** nicht einfach nur den Anfang des Blocks – denn viele Musikstücke beginnen mit ein paar Sekunden digitaler Stille, was die Testfahrt verfälschen würde! Stattdessen klebt **enshark** `16 KiB` vom Blockanfang und `16 KiB` genau aus der Blockmitte zusammen. Nur der eine Spezial-Gang, der auf dieser Teststrecke beide Basis-Gänge schlägt, darf anschließend den gesamten 1-MiB-Block verarbeiten.

![Abbildung 8](images/abb_08.png)

*Abbildung 2.4: Die 32-KiB-Testfahrt (Split-Probe) – **enshark** kombiniert `16 KiB` vom Blockanfang und `16 KiB` aus der Blockmitte zu einer `32.768 Bytes` großen Teststrecke, damit digitale Stille am Dateianfang das Ergebnis nicht verfälscht. Nur der Spezial-Gang (`G2` bis `G5`), der hier beide Basis-Gänge (`G1` und `G6`) schlägt, darf den vollen 1-MiB-Block verarbeiten.*

### 2.2 Die 7 Gänge im Detail: Was passiert im Inneren – und wie geht es wieder zurück?

- **Gang G0 – Der Direktgang (Raw-Bypass):**
  Der Sicherheits-Anker von **enshark**. Wenn kein anderer Gang den Block verkleinern kann, wird der Block unverändert übernommen.

![Abbildung 9](images/abb_09.png)

*Abbildung 2.6: Gang G0 – Der Direktgang (Raw-Bypass) – Wenn ein 1-MiB-Datenblock bereits optimal gepackt ist und durch keinen anderen Gang verkleinert werden kann, wählt **enshark** die direkte Umgehungsstraße und übernimmt die unveränderten Originaldaten (Rohdaten) `1:1` ohne jede Aufblähung.*

- **Gang G1 – Turbo-ZigZag (Der universelle Differenz-Künstler):**
  Gang `G1` ist das vielseitige Arbeitspferd von **enshark** und kommt immer dann zum Zug, wenn Daten nicht völlig chaotisch sind, sondern weiche Übergänge, Trends oder wiederkehrende Abstände aufweisen – etwa bei Musikdateien, Sensorwerten, Bildern oder KI-Tabellen. Statt jedes Byte als großen Einzelwert abzuspeichern, berechnet Turbo-ZigZag die Abstände (Differenzen) zwischen benachbarten Werten und ordnet kleine positive wie negative Abweichungen sauber um die Null herum an.

![Abbildung 10](images/abb_10.png)

*Abbildung 2.7: Gang G1 – Turbo-ZigZag (Der universelle Differenz-Künstler) im Überblick – Durch gezielte Differenzberechnung und dynamische Verschiebung verwandelt **enshark** zusammenhängende Rohdaten in einen hochgradig komprimierbaren Strom kleiner Abweichungen und erzielt den kleinstmöglichen Block für das `.esk`-Archiv.*

  Wie genau das funktioniert, zeigen drei einfache Beispiele aus dem Alltag:

  Stell dir vor, du fährst mit dem Auto gleichmäßig auf der Autobahn und notierst alle 6 Minuten deinen Kilometerstand: `10 km`, `20 km`, `30 km`, `40 km` (du fährst also exakt `100 km/h`). Statt diese immer größer werdenden Kilometerstände abzuspeichern, notierst du einfach nur, wie weit du seit der letzten Messung gefahren bist (die konstante Geschwindigkeit, Ordnung `k = 1`): `+10`, `+10`, `+10`. Aus steigenden Zahlen wird eine langweilige Reihe gleicher Zahlen – ein Traum für jede Kompression!

![Abbildung 11](images/abb_11.png)

*Abbildung 2.8: Gang G1 (Ordnung `k = 1`) – Das Kilometerzähler-Prinzip: Statt ständig wachsende Kilometerstände (`10 km`, `20 km`, `30 km`, `40 km`) in festen Zeitabständen zu speichern, notiert **enshark** nur die zurückgelegte Strecke zum Vorgänger (`+10`, `+10`, `+10`) und verwandelt eine steigende Treppe in eine flache Linie.*

  Was aber, wenn du gleichmäßig Gas gibst, sodass deine Weg-Zeit-Linie auf dem Diagramm wie eine sanft ansteigende Kurve verläuft (Ordnung `k = 2`)? Nehmen wir die Messreihe: `10`, `12`, `16`, `22`.

  - **Beim ersten Abziehen (Geschwindigkeit):** Wir erhalten `2`, `4`, `6` (wird noch größer).
  - **Ziehen wir jetzt ein zweites Mal ab (Beschleunigung / Krümmung):** Wir erhalten `2`, `2`! Plötzlich ist auch die geschwungene Kurve völlig flach!

![Abbildung 12](images/abb_12.png)

*Abbildung 2.9: Gang G1 (Ordnung `k = 2`) – Eine Kurve flach bügeln: Durch zweifaches Abziehen wird aus der ansteigenden Weg-Zeit-Kurve (`10`, `12`, `16`, `22`) über die Geschwindigkeit (`2`, `4`, `6`) eine völlig flache Linie (`+2`, `+2`), während die beiden gespeicherten Anfangswerte (Anker `10` und `2`) die bitgenaue Rückrechnung sichern.*

  Doch wie findet **enshark** beim Entpacken aus diesen flachen Zahlen wieder exakt zur ursprünglichen Kurve zurück? Indem der Decoder den Vorgang einfach umdreht und die gespeicherten Werte mithilfe der beiden Anfangsanker (`10` und `2`) zweimal hintereinander wieder aufsummiert:

![Abbildung 13](images/abb_13.png)

*Abbildung 2.10: Gang G1 (Ordnung `k = 2`) – Der Rückweg (Entpacken): Aus den beiden gespeicherten Ankern (`[10]` und `[2]`) sowie den flachen Abständen (`+2`, `+2`) baut **enshark** durch zweifaches Aufsummieren zuerst die Geschwindigkeit (`2`, `4`, `6`) und anschließend bitgenau die ursprüngliche Kurve (`10`, `12`, `16`, `22`) wieder auf.*

  Doch in einer echten Datei liegen verwandte Zahlen nicht immer direkt nebeneinander. Stell dir einen mehrdimensionalen Datenblock (etwa ein Foto, ein 3D-Modell oder eine KI-Matrix) wie einen Zauberwürfel vor, der aus vielen einzelnen Reihen und hintereinanderliegenden Scheiben besteht. Da der Arbeitsspeicher eines Computers jedoch nur eine einzige lange Linie kennt, werden alle Reihen und Scheiben des Würfels im Speicher wie ein langes Maßband hintereinander ausgerollt. Damit **enshark** trotzdem sowohl nach links (Abstand `s = 1`), nach oben (`s = 32`) als auch eine ganze 3D-Schicht nach hinten (`s = 512` oder `1024`) schauen kann, probiert Gang `G1` verschiedene Sprungweiten `s` aus.

![Abbildung 14](images/abb_14.png)

*Abbildung 2.11: Das Sprungweiten-Prinzip (Strided Memory) – Links: Ein räumlicher 3D-Datenwürfel mit Nachbarn in der Breite (`s = 1`), Höhe (`s = 32`) und Tiefe (`s = 512`). Rechts: Im linearen Computerspeicher liegen alle Bytes hintereinander wie auf einem Maßband, sodass **enshark** durch gezielte Sprungweiten (`s`) dreidimensional durch die Datei hindurchblicken kann.*

  Damit der Entpacker später nicht raten muss, welche Sprungweite `s` und wie viele Rechenstufen `k` beim Packen verwendet wurden, legt **enshark** dem komprimierten Block einen winzigen Bauplan vorne an den Anfang: einen 3-Byte-Steckbrief (`2 Bytes` für die Sprungweite `s`, `1 Byte` für die Ordnung `k`) sowie die allerersten `s · k` Startwerte als unveränderte Anker. Erst dahinter folgen die flach gerechneten Differenzen. So hat der Decoder beim Öffnen sofort alle Startpunkte und die exakte Bauanleitung griffbereit in der Hand.

![Abbildung 15](images/abb_15.png)

*Abbildung 2.12: Gang G1 – Der 3-Byte-Steckbrief & die Anker-Werte (Block-Aufbau) – Oben: Jeder gepackte G1-Block beginnt mit einem 3-Byte-Steckbrief (Sprungweite `s` und Ordnung `k`) sowie den unveränderten `s · k` Start-Ankern, gefolgt von den flachen Differenzen. Unten: So liest der Entpacker diesen Bauplan Schritt für Schritt aus, um den Block bitgenau wiederherzustellen.*

  Und damit beim Abziehen und Wieder-Aufzählen niemals ein Wert ins Negative rutscht oder über die Byte-Grenze von `255` hinauswächst, laufen sämtliche Rechenschritte von Gang `G1` im Hintergrund geschlossen auf unserer 256-Stunden-Uhr (`ℤ/256ℤ`) ab. Ganz gleich, wie oft **enshark** die Differenzen beim Packen bildet: Beim Entpacken dreht der Decoder den Zeiger auf demselben Zifferblatt einfach wieder um exakt dieselben Schritte vorwärts und stellt so jedes einzelne Byte bitgenau wieder her.

![Abbildung 16](images/abb_16.png)

*Abbildung 2.13: Gang G1 auf der 256-Stunden-Uhr (`ℤ/256ℤ`) – Links (Packen): Alle Differenz-Schritte (`k = 1` und `k = 2`) laufen geschlossen auf dem Zifferblatt von `0` bis `255` ab, sodass niemals negative Zahlen oder Überläufe entstehen. Rechts (Entpacken): Beim Zurückrechnen wandert der Zeiger mithilfe der gespeicherten Anker um exakt dieselben Schritte vorwärts und stellt jeden ursprünglichen Byte-Wert bitgenau wieder her.*

- **Gang G2 – Hex-Nibble-Sortierung (64er-Spalten-Trick):**
  Jedes Byte (8 Lichtschalter) lässt sich sauber in zwei halbe Bytes zu je 4 Lichtschaltern teilen – sogenannte Nibbles (Werte von `0` bis `15`). **enshark** legt diese Halb-Bytes in eine Tabelle mit 64 Spalten und liest sie dann nicht mehr zeilenweise, sondern spaltenweise von oben nach unten aus. Warum? Weil in Computerdateien oder KI-Tabellen oft an genau derselben Spaltenposition immer wieder dieselben Vorzeichen- oder Exponenten-Bits stehen. Durch das Spaltenlesen stehen plötzlich hunderte gleiche Werte direkt hintereinander! Beim Entpacken wird die Tabelle einfach wieder zurückgedreht.

![Abbildung 17](images/abb_17.png)

*Abbildung 2.14: Gang G2 – Hex-Nibble-Sortierung (Der 64er-Spalten-Trick) – **enshark** halbiert jedes Byte in sein grobes High-Nibble und feines Low-Nibble und sortiert sie in 64 Spalten untereinander, sodass gleiche Halb-Bytes zu langen, hochkomprimierbaren Reihen gebündelt werden.*

  Doch wie merkt sich **enshark** in der gepackten Datei, welche Halb-Bytes zusammengehören, ohne dabei zusätzlichen Speicherplatz zu verschwenden? Ganz einfach: Da zwei 4-Bit-Halb-Bytes zusammen wieder exakt ein volles 8-Bit-Byte ergeben, klebt **enshark** jeweils zwei sortierte High-Nibbles zu einem neuen Byte zusammen – und direkt dahinter jeweils zwei sortierte Low-Nibbles. Die Gesamtmenge der Bytes bleibt vor dem eigentlichen Packen also exakt gleich (erste Hälfte: alle High-Nibbles, zweite Hälfte: alle Low-Nibbles). Im winzigen Block-Kopf des `.esk`-Archivs notiert **enshark** lediglich den Vermerk „Gang G2“ sowie die ursprüngliche Blocklänge `N`. Beim Entpacken teilt der Decoder den Strom genau in der Mitte, sortiert die 64er-Spalten wieder zurück und fügt jedes High- und Low-Nibble bitgenau zu seinem ursprünglichen Byte zusammen.

![Abbildung 18](images/abb_18.png)

*Abbildung 2.15: Gang G2 – Speichern & Zusammenkleben (Der Rückweg) – Oben: Im Archiv werden jeweils zwei sortierte High-Nibbles (erste Hälfte `N/2`) und zwei Low-Nibbles (zweite Hälfte `N/2`) ohne Zusatzspeicher zu vollen Bytes verklebt und über den Block-Kopf `[G2 | Länge N]` markiert. Unten: Beim Entpacken teilt der Decoder den Strom genau in der Mitte, sortiert die 64er-Spalten zurück und fügt jedes High- und Low-Nibble bitgenau zu seinem ursprünglichen Byte zusammen.*

- **Gang G3 – Der 3D-Tetraeder-Raum (Sparse-rANS – Der räumliche Block-Sortierer):**
  Viele moderne Dateien – von 3D-Modellen und medizinischen Schichtaufnahmen bis hin zu den inneren Zahlenräumen künstlicher Intelligenzen (dem sogenannten *Latent Space*) – sind nicht eindimensional wie ein langer Satz aufgebaut, sondern besitzen eine echte räumliche Struktur entlang mehrerer Achsen (Breite `X`, Höhe `Y` und Tiefe `Z`). Würde ein Packprogramm solche Daten einfach stur Zeile für Zeile ablesen, würden räumlich eng benachbarte Werte auseinandergerissen. Gang `G3` betrachtet den Datenblock deshalb als dreidimensionales Gebilde und sortiert zusammengehörige Nachbarn im Raum neu, bevor die eigentliche Verdichtung beginnt.

![Abbildung 19](images/abb_19.png)

*Abbildung 2.16: Gang G3 – Tetra3D (Der räumliche Block-Sortierer) im Überblick – **enshark** überführt den Datenblock in einen dreidimensionalen Koordinatenraum (`X, Y, Z`), bündelt räumlich benachbarte Werte über Tetraeder-Gruppen und erzeugt daraus einen hochgradig geordneten, 100 % verlustfrei umkehrbaren Datenstrom.*

  - **1. Der 3D-Datenraum & die Brücke zum KI-Latentraum (`X, Y, Z`):**
    Stell dir einen Würfel aus vielen kleinen Bausteinen (Voxeln) vor – genau wie bei einem 3D-Druckmodell oder den übereinanderliegenden Schichten einer Computer-Tomografie. Auch moderne KI-Modelle speichern ihr Wissen in genau solchen mehrdimensionalen Zahlenräumen (Tensoren und Latent-Räumen), in denen verwandte Merkmale wie „Farbe“, „Form“ oder „Bedeutung“ räumlich nah beieinanderliegen. Da der Arbeitsspeicher eines Computers jedoch nur eine einzige flache Byte-Kette kennt, faltet Gang `G3` diesen eindimensionalen Strom im ersten Schritt virtuell in ein dreidimensionales Koordinatengitter aus Breite (`X`), Höhe (`Y`) und Tiefe (`Z`) zurück. So wird sofort sichtbar, welche Werte im Raum tatsächlich direkte Nachbarn sind.

![Abbildung 20](images/abb_20.png)

*Abbildung 2.17: Vom einzelnen Voxel zur 4-Punkt-Pyramide (Tetraeder) – Ein Voxel ist das dreidimensionale Gegenstück zu einem Bildpunkt (Pixel). Indem **enshark** ein Voxel mit seinen drei direkten Nachbarn entlang der Breite (`X`), Höhe (`Y`) und Tiefe (`Z`) verbindet, entsteht eine kompakte 4-Punkt-Pyramide (Tetraeder), die alle drei Raumrichtungen gleichzeitig erfasst.*

  Doch warum wählt **enshark** ausgerechnet eine Pyramide mit genau vier Eckpunkten – und keinen kleinen Würfel mit acht Punkten? Dahinter steckt ein einfaches, aber entscheidendes Gesetz der Geometrie:

  - **Für eine eindimensionale Linie genügen 2 Punkte.**
  - **Für eine flache zweidimensionale Ebene genügen 3 Punkte (ein Dreieck).**
  - **Für einen echten dreidimensionalen Raum braucht man mindestens 4 Punkte, die nicht auf derselben Fläche liegen – genau unsere 4-Punkt-Pyramide (das Tetraeder).**

  Ein kleiner Würfel mit 8 Eckpunkten wäre doppelt so groß und würde feine Kanten oder Übergänge in einem 3D-Modell oder KI-Raum bereits unnötig verwischen. Die 4-Punkt-Pyramide ist dagegen das kleinstmögliche 3D-Werkzeug der Mathematik: Sie greift mit minimalem Aufwand gleichzeitig in Breite, Höhe und Tiefe und hält zusammengehörige Nachbarn so eng und scharf wie möglich beieinander.

![Abbildung 21](images/abb_21.png)

*Abbildung 2.18: Gang G3 – Vom 3D-Block zur geordneten Reihe – **enshark** zerlegt den gesamten dreidimensionalen Datenwürfel in 4-Punkt-Pyramiden (Tetraeder), bündelt räumlich verwandte Nachbarn entlang `X`, `Y` und `Z` zusammen und reiht sie zu einer glatten, hochkomprimierbaren Byte-Folge auf.*

  Da jede 4-Punkt-Pyramide nach einer streng deterministischen Koordinaten-Regel (`X, Y, Z`) gebildet wird, muss **enshark** keine einzelnen Positionstabellen mitspeichern: Beim Entpacken setzt der Decoder die geordnete Byte-Folge anhand der im Block-Kopf hinterlegten Raummaße wieder exakt an ihre ursprünglichen Voxel-Plätze im 3D-Würfel zurück.

![Abbildung 22](images/abb_22.png)

*Abbildung 2.19: Gang G3 – Der Rückweg (Entpacken in den 3D-Würfel) – Anhand der im Block-Kopf hinterlegten Standard-Rastermaße `[G3 | X, Y, Z]` führt der Decoder die sortierte Byte-Folge über die umgekehrte Tetra3D-Regel wieder exakt an ihre ursprünglichen Voxel-Plätze im 3D-Datenwürfel zurück – 100 % verlustfrei und ohne Positionstabellen.*

  Doch wie genau sieht diese „streng deterministische Koordinaten-Regel“ aus? Stell dir den 3D-Datenwürfel wie einen großen Gebäudekomplex aus vielen kleinen `2×2×2`-Zimmer-Würfeln vor. Für jedes dieser kleinen Zimmer gilt im **enshark**-Bauplan eine feste, unveränderliche Laufnummern-Schablone: Zuerst werden die vier Ecken der ersten Pyramide nach einem festen Koordinaten-Schema eingesammelt (zum Beispiel Ecke `(0,0,0)`, Ecke `(1,1,0)`, Ecke `(1,0,1)` und Ecke `(0,1,1)`) und direkt dahinter die vier gegenüberliegenden Ecken der zweiten Pyramide. Weil sowohl der Packer als auch der Entpacker exakt dieselbe Laufnummern-Schablone fest in ihrem Programmcode tragen, braucht **enshark** keine einzige Positionstabelle mitzuspeichern.

![Abbildung 23](images/abb_23.png)

*Abbildung 2.20: Gang G3 – Die feste Koordinaten-Schablone im `2×2×2`-Würfel – Jeder kleine `2×2×2`-Baustein (8 Voxel) wird nach einer unveränderlichen Bauplan-Regel in zwei komplementäre 4-Punkt-Pyramiden zerlegt (Pyramide A: `(0,0,0)`, `(1,1,0)`, `(1,0,1)`, `(0,1,1)` und Pyramide B: die 4 gegenüberliegenden Ecken). Weil Packer und Entpacker dieselbe Schablone im Programmcode tragen, wird keine einzige Positionstabelle benötigt.*

  Da **enshark** bei mehrdimensionalen Blöcken feste, effiziente Standard-Rastermaße (Geometrie-Kandidaten `X, Y, Z`) prüft und jede 4-Punkt-Pyramide nach einer streng deterministischen Koordinaten-Regel bildet, muss keine einzige Positionstabelle mitgespeichert werden – eventuelle Rand- oder Rest-Bytes, die kein vollständiges Tetraeder mehr füllen, werden einfach unverändert am Blockende mitgeführt. Beim Entpacken setzt der Decoder die geordnete Byte-Folge anhand der im Block-Kopf hinterlegten Raummaße `[G3 | X, Y, Z]` wieder exakt an ihre ursprünglichen Voxel-Plätze im 3D-Würfel zurück.

  Doch warum spart allein dieses geschickte Umsortieren am Ende tatsächlich Speicherplatz? Ganz einfach: Gang `G3` verändert die Zahlen selbst noch gar nicht, sondern sorgt wie ein guter Bibliothekar für perfekte Ordnung im Regal. Wenn die vier Ecken einer Pyramide im echten 3D-Objekt oder KI-Modell räumlich direkt beieinanderliegen, haben sie fast immer sehr ähnliche oder sogar identische Werte (zum Beispiel ähnliche Farb-, Helligkeits- oder Gewichtswerte). Indem **enshark** diese vier Nachbarn im Datenstrom direkt hintereinanderstellt, entstehen lange, ruhige Ketten aus fast gleichen Zahlen. Genau solche ruhigen Ketten lassen sich im direkt anschließenden finalen Kompressionsschritt auf einen winzigen Bruchteil ihrer ursprünglichen Größe eindampfen – während das vorherige Durcheinander kaum geschrumpft wäre.

![Abbildung 24](images/abb_24.png)

*Abbildung 2.21: Gang G3 – Warum Umsortieren Speicherplatz spart (Der Bibliothekar-Trick) – Links: Im unsortierten Speicher springen die acht Werte wild auf und ab (`18, 205, 19, 204, 20, 205, 18, 203`) und lassen sich schlecht verdichten. Rechts: Durch die Tetra3D-Ordnung stehen die jeweils vier räumlich benachbarten Ecken einer Pyramide direkt hintereinander (Pyramide 1: `18, 19, 20, 18` und Pyramide 2: `205, 204, 205, 203`) – diese ruhigen 4er-Ketten lassen sich anschließend auf einen Bruchteil ihrer Größe eindampfen.*

- **Gang G4 – Bit-Ebenen-Röntgenblick (Das Pascalsche Dreieck):**
  Manche Datenblöcke – etwa aus wissenschaftlichen Messreihen, Sensoren oder fein abgestuften KI-Gewichten – wirken auf den ersten Blick wie eine bunte Folge unterschiedlicher Zahlen. Doch wenn man sie wie unter einem Röntgengerät Schicht für Schicht durchleuchtet, zeigt sich oft eine erstaunliche Ruhe in den einzelnen Bits. Genau das nutzt Gang `G4` aus: **enshark** trennt die acht Lichtschalter jedes Bytes in acht eigenständige Folien auf und verwandelt dünn besetzte Bit-Zeilen mithilfe des berühmten Pascalschen Dreiecks verlustfrei in winzige Kombinatorik-Platznummern.

  - **1. Der Röntgenblick: Warum 8 durchsichtige Folien plötzlich Ruhe in die Zahlen bringen:**
    Erinnere dich an unser Bild aus Kapitel 1: Jedes Byte besteht aus 8 Lichtschaltern (Bits) von links (Bit 7, dem großen 128er-Schalter) bis rechts (Bit 0, dem kleinen 1er-Schalter). Wenn sich Zahlen in einer Datei nur leicht verändern – zum Beispiel `12`, `14`, `13`, `15` –, wechselt auf der Anzeige ständig der Gesamtwert. Doch schaut man sich die einzelnen Schalterpositionen getrennt an, passiert etwas Verblüffendes: Die oberen Schalter bleiben über hunderte Bytes hinweg völlig unverändert auf AUS (`0`). **enshark** legt deshalb alle ersten Schalter auf Folie 7, alle zweiten auf Folie 6 und so weiter bis hinunter zu Folie 0. Zusätzlich vergleicht **enshark** auf jeder Folie jede neue Zeile mit der vorherigen (per `XOR`-Unterschied), sodass selbst eine Folie voller Einsen sofort zu einer ruhigen Fläche aus fast reinen Nullen wird.

![Abbildung 25](images/abb_25.png)

*Abbildung 2.22: Gang G4 (Stufe 1) – Der Röntgenblick in 8 Bit-Ebenen – Während sich bei der Zahlenfolge `12, 14, 13, 15` der Gesamtwert ständig ändert, bleiben die oberen Schalter (Folie 7 bis Folie 4) komplett auf `0` stehen. Durch das Auftrennen in acht durchsichtige Bit-Folien isoliert **enshark** die ruhigen Schichten von den unruhigen unteren Bits.*

![Abbildung 26](images/abb_26.png)

*Abbildung 2.23: Gang G4 – Bit-Ebenen & Pascalsches Dreieck (Der Röntgenblick) im Überblick – **enshark** zerlegt jedes Byte wie durch Röntgen-Folien in acht einzelne Bit-Ebenen (Bit 7 bis Bit 0) und wandelt dünn besetzte 64-Bit-Zeilen mithilfe des Pascalschen Dreiecks verlustfrei in eine winzige Kombinatorik-Platznummer um (z. B. `11 Bits` statt `64 Bits`).*

  - **2. Das Pascalsche Dreieck: Ein jahrhundertealtes Zahlendreieck als Kompressions-Wunder:**
    Bevor wir sehen, wie **enshark** diese ruhigen Bit-Folien schrumpft, lohnt sich ein Blick auf eines der faszinierendsten Werkzeuge der gesamten Mathematik: das Pascalsche Dreieck, benannt nach dem französischen Mathematiker Blaise Pascal im 17. Jahrhundert, dessen Muster bereits Jahrhunderte zuvor in Indien, Persien und China entdeckt wurden.

    Das Bauprinzip hinter diesem großen Namen ist dabei verblüffend zugänglich – man braucht dafür weder höhere Mathematik noch einen Taschenrechner, sondern lediglich einfaches Zusammenzählen: Man beginnt ganz oben an der Spitze mit einer `1` und setzt an den linken und rechten Außenrand ebenfalls immer eine `1`. Jede Zahl im Inneren entsteht einfach dadurch, dass man die beiden Zahlen direkt schräg darüber addiert:

    - **Spitze:** `1`
    - **Reihe 1:** `1   1`
    - **Reihe 2:** `1   2   1`   (denn `1 + 1 = 2`)
    - **Reihe 3:** `1   3   3   1`   (denn `1 + 2 = 3` und `2 + 1 = 3`)
    - **Reihe 4:** `1   4   6   4   1`   (denn `1 + 3 = 4`, `3 + 3 = 6` und `3 + 1 = 4`)

![Abbildung 27](images/abb_27.png)

*Abbildung 2.24: Das Pascalsche Dreieck – Die Zählweise ab Null – Links: Mathematiker zählen die Spitze als Reihe 0, sodass Reihe 4 die fünfte Zeile von oben ist (`1 – 4 – 6 – 4 – 1`). Rechts: Auch innerhalb einer Reihe beginnt die Zählung links bei Position 0 (0 von 4 Schaltern), sodass Position 2 in der Mitte die Zahl `6` liefert (exakt 6 Möglichkeiten für 2 von 4 Schaltern).*

    Doch warum ist dieses harmlos wirkende Zahlendreieck für die Informatik so wertvoll? Es verrät ohne jede komplizierte Multiplikation sofort, wie viele Möglichkeiten es gibt, aus einer Reihe von Schaltern eine bestimmte Anzahl einzuschalten. Wichtig ist dabei nur ein kleiner Trick beim Abzählen: Mathematiker beginnen sowohl von oben (bei der Spitze) als auch von links immer bei der Null zu zählen.

    Schau unter dieser Zählweise in Reihe 4 (die fünfte Zeile von oben: `1 – 4 – 6 – 4 – 1`) auf die Zahl `6` genau in der Mitte:

    - **Ganz links (Position 0):** `1` Möglichkeit, `0` von `4` Schaltern einzuschalten (alle AUS).
    - **Zweite Zahl (Position 1):** `4` Möglichkeiten, genau `1` von `4` Schaltern einzuschalten.
    - **In der Mitte (Position 2):** Exakt `6` verschiedene Möglichkeiten, genau `2` von `4` Schaltern einzuschalten!

    Und genau diese Eigenschaft nutzt **enshark**, um aus einer langen 64-Bit-Zeile eine winzige Platznummer zu berechnen.

    Schauen wir uns genau diese Zahl `6` aus Reihe 4 in der Praxis an: Stell dir eine kleine Reihe mit 4 Lichtschaltern vor, von denen genau 2 eingeschaltet sind (`1 = AN`, `0 = AUS`). Das Pascalsche Dreieck verrät nicht nur sofort, dass es exakt `6` verschiedene Muster gibt – es erlaubt es **enshark** auch, jedes dieser Muster eindeutig von Platz 1 bis Platz 6 durchzunummerieren:

![Abbildung 28](images/abb_28.png)

*Abbildung 2.25: Kombinatorik – Alle 6 Möglichkeiten („2 aus 4“) im Überblick – Die Zahl `6` aus Reihe 4 des Pascalschen Dreiecks zeigt, dass es exakt sechs verschiedene Kombinationen gibt, 2 von 4 Schaltern einzuschalten. Statt alle vier Schalter einzeln zu speichern, merkt sich **enshark** einfach nur deren eindeutige Platznummer (Platz 1 bis Platz 6).*

  - **3. Der große Maßstab: Wie aus 64 Bits 11 Bits werden – und wieder bitgenau zurück:**
    Genau dieses Prinzip überträgt **enshark** nun auf die ruhigen Bit-Folien aus Stufe 1 – nur in einem größeren Maßstab: Statt 4 Schalter betrachtet Gang `G4` jeweils `64 Bits` einer Folie auf einmal. Zählt **enshark** in einer solchen 64-Bit-Zeile zum Beispiel nur `k = 2` eingeschaltete Einsen, verrät Reihe 64 des Pascalschen Dreiecks sofort, dass es dafür genau `2.016` mögliche Schalterstellungen gibt.

    - **Beim Komprimieren (Packen):** Statt alle `64 Bits` einzeln abzuspeichern, notiert **enshark** lediglich die Anzahl der Einsen (`k = 2`, benötigt `7 Bits`) und die eindeutige Kombinatorik-Platznummer dieses Musters. Weil sich alle `2.016` möglichen Plätze mit nur `11 Bits` durchnummerieren lassen (`2¹¹ = 2.048`), schrumpft die Platznummer einer kompletten 64-Bit-Zeile auf kompakte `11 Bits` zusammen (insgesamt `18` statt `64 Bits` – eine Ersparnis von über `71 Prozent`, ganz ohne jede Schätzung).
    - **Beim Dekomprimieren (Entpacken):** Der Entpacker liest die Anzahl `k` und die gespeicherte Platznummer und schlägt im Pascalschen Dreieck einfach den zugehörigen Kombinatorik-Pfad wieder nach. So setzt er jede einzelne `1` und jede `0` bitgenau wieder an ihre ursprüngliche Position in der 64-Bit-Zeile zurück, bevor die acht Bit-Folien wieder zu den exakten Original-Bytes verschmolzen werden.

![Abbildung 29](images/abb_29.png)

*Abbildung 2.26: Gang G4 – Der Rückweg (Entpacken aus der Platznummer) – Links: Der Entpacker liest die Anzahl der Einsen (`k = 2`) und die kompakte 11-Bit-Platznummer aus. Mitte: Über das Pascalsche Dreieck schlägt er die exakten Positionen der Einsen nach und stellt die vollständige 64-Bit-Zeile bitgenau wieder her. Rechts: Anschließend werden die acht rekonstruierten Bit-Folien wieder zu den ursprünglichen Original-Bytes (`12, 14, 13, 15`) verschmolzen.*

    Vielleicht fragst du dich jetzt: Wie riesig muss dieses Pascalsche Dreieck im Computer eigentlich sein, um alle Möglichkeiten einer 64-Bit-Zeile abzudecken? Die Antwort ist überraschend bescheiden: Das Dreieck besteht aus genau `65` Reihen (Reihe 0 bis Reihe 64) mit insgesamt `2.145` einzelnen Zahlen – und belegt im Arbeitsspeicher winzige `17 Kilobyte`, also weniger Platz als ein einziges kleines Symbolbild. Und trotzdem steckt darin gewaltige Rechenkraft: Während ganz außen immer Einsen stehen (für „alle Schalter AUS“ oder „alle Schalter AN“), verrät die Zahl genau in der Mitte von Reihe 64 („32 aus 64“), dass es über `1,83 Trillionen` verschiedene Möglichkeiten gibt, genau die Hälfte der 64 Schalter einzuschalten – und **enshark** findet jede beliebige dieser Kombinationen in wenigen Nanosekunden.

![Abbildung 30](images/abb_30.png)

*Abbildung 2.27: Das 64-Bit-Pascal-Dreieck – Winzig im Speicher, riesig in der Kraft – Links: Das vollständige Dreieck bis Reihe 64 (`65` Reihen mit `2.145` Zahlen) belegt im Arbeitsspeicher nur `17 Kilobyte` – weniger Platz als ein kleines Symbolbild. Rechts: Dennoch umfasst allein die mittlere Position („32 von 64 Schaltern AN“) exakt `1.832.624.140.942.590.534` (über `1,83 Trillionen`) mögliche Kombinationen, die **enshark** in wenigen Nanosekunden exakt nachschlägt.*

- **Gang G5 – Das Kurzzeitgedächtnis (MTF + 3D-Tetraeder):**
  Viele Dateien – etwa Texte, Programmcodes, Datenbank-Tabellen oder strukturierte Protokolle – bestehen nicht aus sanften Zahlenwellen, sondern aus einem begrenzten Vorrat an Zeichen und Byte-Werten, die immer wieder in kurzen Abständen auftauchen. Genau für solche Fälle besitzt **enshark** ein eingebautes Kurzzeitgedächtnis: Gang `G5` kombiniert das sogenannte Move-To-Front-Verfahren (`MTF`) mit unserem bereits bekannten 3D-Tetraeder-Motor. Häufig genutzte Werte wandern wie auf einem Bücherstapel blitzschnell nach ganz oben auf Platz 0, wodurch ein unruhiger Datenstrom in eine lange Reihe aus Nullen verwandelt und anschließend räumlich hochverdichtet wird.

![Abbildung 31](images/abb_31.png)

*Abbildung 2.28: Gang G5 – Das Kurzzeitgedächtnis (MTF + 3D-Tetraeder) im Überblick – **enshark** sortiert häufig auftretende Byte-Werte nach dem Move-To-Front-Prinzip wie auf einem Bücherstapel nach ganz oben auf Platz 0 (1), verwandelt die Daten dadurch in einen ruhigen Strom aus Nullen (2) und verdichtet diesen anschließend über den 3D-Tetraeder-Motor (3) 100 % verlustfrei.*

  - **1. Der Bücherstapel in Aktion: Wie aus bunten Zeichen Nullen werden:**
    Stell dir auf deinem Schreibtisch einen ordentlichen Bücherstapel vor. In der echten **enshark**-Engine liegen auf diesem Stapel alle `256` möglichen Byte-Werte (von `0` bis `255`) fein säuberlich der Reihe nach geordnet – zur Veranschaulichung genügt hier ein kleiner Stapel aus vier Büchern (`A` auf Platz 0, `B` auf Platz 1, `C` auf Platz 2 und `D` auf Platz 3).

    Liest **enshark** nun die Zeichenfolge `„B, B, B, A“` ein, passiert Folgendes:

    - **Erstes „B“:** **enshark** schaut nach, wo Buch `B` liegt (auf Platz 1), notiert sich die Zahl `1` und legt Buch `B` anschließend ganz oben auf Platz 0 (Buch `A` rutscht dadurch auf Platz 1).
    - **Zweites und drittes „B“:** Da Buch `B` jetzt bereits ganz oben auf Platz 0 liegt, notiert **enshark** zweimal hintereinander schlicht die `0`!
    - **Darauf folgendes „A“:** Buch `A` wartet direkt darunter auf Platz 1 – **enshark** notiert also die `1` und holt Buch `A` wieder nach ganz oben.

    Aus der Buchstabenfolge `„B, B, B, A“` ist so die kompakte Zahlenreihe `„1, 0, 0, 1“` geworden. Je öfter sich bestimmte Werte oder Muster in einer Datei abwechseln oder wiederholen, desto länger werden die Ketten aus Nullen und Einsen – ein ideales Futter für die anschließende Verdichtung.

![Abbildung 32](images/abb_32.png)

*Abbildung 2.29: Gang G5 (Stufe 1) – Der Bücherstapel in Aktion (Move-To-Front) – Ausgehend vom geordneten Startstapel (`A, B, C, D` auf den Plätzen 0 bis 3) notiert **enshark** für jedes gelesene Zeichen dessen aktuelle Platznummer und legt es sofort nach ganz oben auf Platz 0. Aus `„B, B, B, A“` entsteht so die ruhige Zahlenfolge `„1, 0, 0, 1“`.*

  - **2. Das Doppel-Gespann (MTF + 3D-Tetraeder): Warum enshark zweimal hintereinander sortiert:**
    Nach dem Bücherstapel-Trick (`MTF`) bestehen die Daten zwar nur noch aus sehr kleinen Platznummern – wie unserer Folge `„1, 0, 0, 1“` aus dem Beispiel oben. Doch wenn sich ganze Datensätze, Tabellenzeilen oder Programmstrukturen regelmäßig wiederholen, taucht genau dieses Muster immer wieder abwechselnd auf (etwa `„1, 0, 0, 1“` in der ersten Zeile und wieder `„1, 0, 0, 1“` in der zweiten Zeile – zusammen `8` Zahlen). Genau hier schaltet Gang `G5` seinen zweiten Motor hinzu und schickt die MTF-Platznummern direkt durch den bereits bekannten 3D-Tetraeder-Sortierer: Genau wie beim `2×2×2`-Würfel aus Gang `G3` greifen hier zwei 4-Punkt-Pyramiden ineinander. Die erste Pyramide bündelt die vier Nullen an ihren vier Ecken, die zweite Pyramide die vier Einsen – und heraus kommen zwei lange, ruhige Blöcke (`„0, 0, 0, 0 | 1, 1, 1, 1“` ). Erst dieses Zusammenspiel holt aus strukturierten Dateien die maximale Verdichtung heraus.

![Abbildung 33](images/abb_33.png)

*Abbildung 2.30: Gang G5 (Stufe 2) – Das Doppel-Gespann (MTF + 3D-Tetraeder) – Links: Die MTF-Ausgabe liefert unsere kompakte Platznummern-Folge aus Stufe 1 über zwei wiederkehrende Zeilen hinweg (insgesamt `8` Zahlen: `1, 0, 0, 1` und `1, 0, 0, 1`). Mitte & Rechts: Zwei 4-Punkt-Pyramiden (Tetraeder A für die vier Nullen, Tetraeder B für die vier Einsen) greifen alle `8` Werte räumlich ab und reihen sie zu geschlossenen Ketten identischer Zahlen auf (`0, 0, 0, 0 | 1, 1, 1, 1`).*

  - **3. Der Rückweg (Entpacken): In zwei klaren Schritten zurück zum Original:**
    Damit der Entpacker aus den verdichteten Blöcken wieder die exakte Originaldatei herstellt, läuft Gang `G5` beim Öffnen des Archivs einfach exakt rückwärts – und kommt dabei völlig ohne gespeicherte Positionstabellen aus.

    Im ersten Entpack-Schritt liegen dem Decoder die zwei sortierten Vierer-Blöcke `„0, 0, 0, 0“` (für Tetraeder A) und `„1, 1, 1, 1“` (für Tetraeder B) vor. Doch woher weiß er, in welcher Reihenfolge diese acht Zahlen ursprünglich standen? Hier greift dieselbe feste 3D-Koordinaten-Schablone im `2×2×2`-Raumwürfel wie in Gang `G3` (unsere zwei Vierer-Zeilen sind dabei lediglich die flach ausgerollte Speicher-Ansicht dieses Würfels): Beim Packen hatte Tetraeder A die vier Null-Positionen im Raum eingesammelt und Tetraeder B die vier Eins-Positionen. Weil der Decoder exakt dieselbe Schablone fest in seinem Bauplan trägt, verteilt er die vier Nullen von Tetraeder A und die vier Einsen von Tetraeder B einfach wieder auf ihre ursprünglichen Plätze zurück. Sofort stehen wieder die exakten MTF-Platznummern `„1, 0, 0, 1“` und `„1, 0, 0, 1“` bereit – ohne dass dafür auch nur ein einziges Zusatz-Bit gespeichert werden musste.

![Abbildung 34](images/abb_34.png)

*Abbildung 2.31: Gang G5 (Stufe 3a) – Das 3D-Tetraeder umkehren – Anhand der fest einprogrammierten 3D-Koordinaten-Schablone im `2×2×2`-Würfel verteilt der Decoder die vier Nullen von Tetraeder A und die vier Einsen von Tetraeder B wieder auf ihre ursprünglichen Raumplätze zurück und stellt so die exakten MTF-Platznummern-Folgen (`1, 0, 0, 1` und `1, 0, 0, 1`) bitgenau wieder her.*

  - **4. Der Bücherstapel rückwärts (MTF-Umkehrung zum exakten Original):**
    Nachdem der Decoder die Platznummern-Folge `„1, 0, 0, 1“` zurückgewonnen hat, legt er auf seinem eigenen Schreibtisch exakt denselben geordneten Startstapel an wie der Packer am Anfang (im echten Betrieb alle `256` Bytes von `0` bis `255`, in unserem Beispiel `A` auf Platz 0, `B` auf Platz 1, `C` auf Platz 2 und `D` auf Platz 3). Jetzt arbeitet er die Zahlen einfach der Reihe nach ab:

    - **Liest `1`:** Er greift auf Platz 1 des Stapels, findet dort Buch `B`, gibt `„B“` als erstes Original-Zeichen aus und legt Buch `B` anschließend nach ganz oben auf Platz 0.
    - **Liest `0` und `0`:** Zweimal hintereinander greift er ganz oben auf Platz 0, gibt zweimal `„B“` aus – und Buch `B` bleibt oben liegen.
    - **Liest `1`:** Jetzt greift er wieder auf Platz 1, wo inzwischen Buch `A` wartet, gibt `„A“` aus und legt Buch `A` nach oben (womit der Stapel wieder exakt in der Ausgangsordnung `A, B, C, D` liegt).

    So entsteht aus `„1, 0, 0, 1“` bitgenau die ursprüngliche Zeichenfolge `„B, B, B, A“` (und über beide Zeilen hinweg wieder `„B, B, B, A, B, B, B, A“` ). Weil Packer und Entpacker denselben Standard-Startstapel nutzen und jeden Griff identisch nach oben sortieren, braucht **enshark** für dieses Kurzzeitgedächtnis kein einziges zusätzliches Speicher-Byte.

![Abbildung 35](images/abb_35.png)

*Abbildung 2.32: Gang G5 (Stufe 3b) – Der Bücherstapel rückwärts (MTF-Umkehrung) – Ausgehend vom identischen Standard-Startstapel (`A, B, C, D` auf Platz 0 bis 3) liest der Decoder die Platznummern (`1, 0, 0, 1`) der Reihe nach aus, gibt das gefundene Zeichen aus und legt es nach oben. So entsteht 100 % verlustfrei und ohne Zusatz-Tabelle wieder die exakte Originalfolge `„B, B, B, A“`.*

- **Gang G6 – Das Wheel-8-Spiralrad (Der Takt-Sortierer für wiederkehrende 8er-Rhythmen):**
  Viele moderne Dateien – etwa 64-Bit-Messwerte, wissenschaftliche Gleitkommazahlen, mehrkanalige Audiospuren oder strukturierte Programmpakete – schlagen in einem strengen 8-Byte-Takt. Würde ein Packprogramm diesen Strom einfach stur von links nach rechts lesen, lägen ganz unterschiedliche Byte-Rollen (wie Vorzeichen, grobe Größenordnung und feine Nachkommastellen) bunt gemischt direkt hintereinander. Gang `G6` wickelt den Datenstrom deshalb wie auf ein Spiralrad mit genau acht Speichen (Speiche 0 bis Speiche 7) auf: Jedes Byte landet exakt auf der Speiche seiner Taktposition, sodass alle Werte derselben Rolle in glatten, ruhigen Spuren hintereinanderliegen – bevor der anschließende Feinschliff sie auf einen Bruchteil ihrer Größe verdichtet.

![Abbildung 36](images/abb_36.png)

*Abbildung 2.33: Gang G6 – Das Wheel-8-Spiralrad im Überblick – **enshark** führt wiederkehrende 8-Byte-Takte (1) auf ein virtuelles Spiralrad mit acht Speichen (2), sodass zusammengehörige Taktpositionen (Speiche 0 bis Speiche 7) in glatten, gleichförmigen Spuren gebündelt und anschließend 100 % verlustfrei verdichtet werden (3).*

  - **1. Der 8-Byte-Herzschlag: Warum 64-Bit-Werte im linearen Speicher wie eine Zickzack-Reihe wirken:**
    Moderne Computer, KI-Systeme und wissenschaftliche Messgeräte rechnen fast durchgehend mit sogenannten 64-Bit-Zahlen. Weil ein Byte aus 8 Bits besteht, belegt jede einzelne dieser Zahlen im Arbeitsspeicher exakt `8 Bytes` am Stück (Position 0 bis Position 7). Dabei hat jedes dieser acht Bytes eine völlig andere Aufgabe: Ganz vorne stehen Vorzeichen und grobe Größenordnung (der „Kopf“ der Zahl), in der Mitte folgen die mittleren Stellen und ganz hinten sitzen die feinen Nachkomma-Details.

    Schau dir in einem konkreten Beispiel drei leicht ansteigende Messwerte an (etwa drei Temperatur- oder Sensormessungen kurz hintereinander):

    - **Messung 1:**   `0 | 64 | 0 | 0 | 0 | 12 | 85 | 140`
    - **Messung 2:**   `0 | 64 | 0 | 0 | 0 | 12 | 86 | 142`
    - **Messung 3:**   `0 | 64 | 0 | 0 | 0 | 12 | 87 | 145`

    Betrachtet man diese drei Messungen untereinander, fällt sofort eine enorme Ruhe auf: Der vordere Teil (`0, 64, 0, 0, 0, 12`) bleibt bei allen drei Messungen komplett gleich, und nur ganz hinten bewegen sich die Werte sanft weiter (`85 → 86 → 87` und `140 → 142 → 145`). Doch im Arbeitsspeicher des Computers stehen diese Zahlen nicht schön untereinander, sondern als eine einzige lange, flache Zeile: `„0, 64, 0, 0, 0, 12, 85, 140, 0, 64, 0, 0, 0, 12, 86, 142 …“`. Verwandte Bytes liegen dadurch immer genau 8 Schritte auseinander, während dazwischen völlig unterschiedliche Byte-Rollen wie eine wilde Zickzack-Kurve auf- und abspringen.

![Abbildung 37](images/abb_37.png)

*Abbildung 2.34: Gang G6 (Stufe 1a) – Aufbau einer 64-Bit-Zahl aus 8 Bytes – Jede 64-Bit-Zahl belegt im Arbeitsspeicher exakt `8 Bytes` (Byte 0 bis Byte 7), wobei jede Taktposition eine feste Aufgabe übernimmt: vom groben Kopf und der Größenordnung vorne über den Mittelteil bis zu den feinen Nachkomma-Details ganz hinten.*

![Abbildung 38](images/abb_38.png)

*Abbildung 2.35: Gang G6 (Stufe 1b) – Drei 64-Bit-Takte im linearen Speicher – Während die vorderen Bytes (`0, 64, 0, 0, 0, 12`) über alle drei Messungen hinweg identisch bleiben und sich nur die hinteren Stellen leicht verändern (`85 → 86 → 87` sowie `140 → 142 → 145`), liegen zusammengehörige Byte-Rollen im linearen Speicher immer genau 8 Schritte auseinander.*

    Genau dieser strenge 8-Byte-Rhythmus – wie er in wissenschaftlichen Messreihen, KI-Modellen oder industriellen Sensor- und Steuerungsdaten (nach dem `IEEE-754`-Standard) millionenfach vorkommt – ist das ideale Spielfeld für **enshark**: Statt über die ständigen 8er-Sprünge zu stolpern, nutzt Gang `G6` diesen Takt gezielt aus und wickelt den gesamten Datenstrom auf sein achtteiliges Spiralrad auf.

  - **2. Das 8-Speichen-Spiralrad in Aktion: Wie aus dem Zickzack acht glatte Spuren werden:**
    Um diesen 8-Byte-Herzschlag zu bändigen, wickelt **enshark** den Datenstrom in Stufe 2 auf ein virtuelles Spiralrad mit genau acht Speichen auf (Speiche 0 bis Speiche 7). Die Regel dahinter ist denkbar einfach: Jedes Byte wandert beim Einlesen genau auf die Speiche, die seiner Taktposition innerhalb der 64-Bit-Zahl entspricht.

    Schauen wir uns das direkt an unseren drei Messwerten (`M1`, `M2` und `M3`) an:

    - **Alle ersten Bytes (Position 0) landen auf Speiche 0:**   `0, 0, 0`   (völlig konstant!)
    - **Alle zweiten Bytes (Position 1) landen auf Speiche 1:**  `64, 64, 64` (völlig konstant!)
    - **Die mittleren Bytes (Position 2 bis 4) auf Speiche 2–4:** `0, 0, 0`   (völlig konstant!)
    - **Alle sechsten Bytes (Position 5) landen auf Speiche 5:** `12, 12, 12` (völlig konstant!)
    - **Alle siebten Bytes (Position 6) landen auf Speiche 6:**  `85, 86, 87` (sanfter Anstieg um `+1`)
    - **Alle achten Bytes (Position 7) landen auf Speiche 7:**   `140, 142, 145` (winzige Schritte `+2`, `+3`)

    Statt einer wild springenden Zickzack-Reihe liegen nun alle acht Byte-Rollen fein säuberlich in eigenen Spuren hintereinander. Auf sechs der acht Speichen stehen nur noch identische Zahlenreihen, und selbst auf Speiche 6 und 7 folgen die Werte einer ruhigen, fast geraden Linie – ein gefundenes Fressen für den anschließenden Feinschliff und die finale Verdichtung.


  - **3. Der Rückweg (Entpacken): Reißverschlussartig zurück zum exakten Original:**
    Auch bei Gang `G6` gilt das oberste **enshark**-Gesetz: Keine einzige Positionstabelle muss mitgespeichert werden. Wenn der Entpacker das Archiv öffnet, entnimmt er dem kleinen Block-Kopf lediglich die Information „Gang G6“ sowie die Gesamtanzahl der Bytes im Block. Teilt der Decoder diese Gesamtlänge durch `8`, kennt er sofort die exakte Länge jeder einzelnen Speichen-Spur (eventuelle Rest-Bytes am Blockende, die keinen vollen 8er-Takt mehr füllen, werden einfach unverändert angehängt).

    Anschließend dreht der Decoder das Spiralrad wie einen Reißverschluss wieder rückwärts ab: Er nimmt jeweils das erste Byte von Speiche 0 bis Speiche 7 und setzt daraus wieder den kompletten ersten 64-Bit-Messwert (`M1: 0, 64, 0, 0, 0, 12, 85, 140`) zusammen. Danach folgt das jeweils zweite Byte aller acht Speichen für `M2`, das dritte für `M3` und so weiter – bis jeder einzelne Messwert wieder bitgenau an seinem ursprünglichen Speicherplatz steht.

![Abbildung 39](images/abb_39.png)

*Abbildung 2.37: Gang G6 (Stufe 3) – Der Rückweg (Das Spiralrad abwickeln) – Anhand der im Block-Kopf notierten Blocklänge kennt der Decoder die exakte Länge jeder Speichen-Spur und fädelt die Werte von Speiche 0 bis Speiche 7 wie einen Reißverschluss zurück in die ursprünglichen 8-Byte-Takte (`M1, M2, M3`) – zu 100 % verlustfrei und ohne Hilfstabellen.*

  > **Praxis-Check: Was passiert bei „Ausreißer-Bytes“ oder Takt-Verschiebungen (Stör-Entropie)?**
  > In realen Dateien läuft ein 8-Byte-Takt selten über Millionen Bytes ohne jede Störung durch – mal schlägt ein Sensor kurz aus, mal schiebt sich ein Steuerbyte dazwischen. Viele befürchten hier sofort ein „Aufblähen“ der Daten durch steigende Entropie. **enshark** fängt genau diesen Effekt auf drei Ebenen ab:
  > 1. **100 % Verlustfreiheit bleibt unantastbar:** Da das Spiralrad ausschließlich bijektiv umsortiert, landet jedes Störbyte schlicht auf seiner zugewiesenen Speiche und kehrt beim Abwickeln bitidentisch an seinen Ursprungsort zurück.
  > 2. **Lokale Isolation einzelner Ausreißer:** Weicht ein einzelnes Byte vom Muster ab, entsteht auf genau dieser einen Speiche ein kurzer lokaler Entropie-Ausschlag. Der nachgeschaltete `rANS-256`-Codierer spendiert diesem einen Ausreißer schlicht ein paar Bits mehr (`~8–10 Bits` statt `1–2 Bits`), während alle übrigen Speichen und die nachfolgenden Takte ungestört glatt weiterlaufen.
  > 3. **Phasenfreier Schutz bei dauerhaftem Takt-Versatz:** Wird durch ein eingeschobenes Byte der gesamte 8-Byte-Rhythmus um eine Position verschoben, erkennt die `SBW2 v4`-KI den nachlassenden Takt sofort über ihre 36 Sensoren und wechselt beim nächsten Chunk auf einen taktunabhängigen Operator – unterstützt vom **phasenfreien Gear-Hash-Deduplikator**, der wiederkehrende Muster völlig unabhängig vom Byte-Versatz findet. Und sollte ein Bereich komplett chaotisch werden, greift sofort das **MDL-Veto (`COL_00_RAW_BYPASS`)** und verhindert jedes Aufblähen der Datei.

### 2.3 Gesamtübersicht: Wie alle sieben Gänge (G0 bis G6) zusammenspielen – und das `.esk`-Archiv entsteht

Nachdem wir alle Spezialwerkzeuge einzeln kennengelernt haben, zeigt der Blick auf das Gesamtsystem, wie **enshark** sie in Bruchteilen einer Sekunde dirigiert. Statt eine Datei stur durch einen einzigen Algorithmus zu pressen, zerlegt **enshark** die Eingabedaten in handliche Datenblöcke und führt jeden Block durch eine mehrstufige adaptive Pipeline:

- **Gang G0 (Raw Bypass / 1:1-Direktdurchlauf):** Erkennt **enshark** bereits beim ersten 16-KiB-Rauschtest („Entropy Noise Check“), dass ein Block aus völlig zufälligen oder bereits verschlüsselten Daten besteht, schaltet das Getriebe sofort in den Leerlauf und speichert den Block unverändert `1:1` – ohne Rechenzeit zu verschwenden oder die Datei aufzublähen.
- **Gang G1 (Turbo-ZigZag) & Gang G6 (Wheel-8-Spiralrad):** Diese beiden schnellen Vollblock-Gänge („Fast Full-Block Gears“) verarbeiten den gesamten Block direkt am Stück – Gang `G1` glättet sanfte Zahlenwellen mit Vorzeichenwechsel, während Gang `G6` wiederkehrende 8-Byte-Takte (etwa 64-Bit-Zahlen) auf acht ruhige Speichen-Spuren sortiert.
- **Gang G2 (Hex-Nibble), Gang G3 (3D-Tetraeder), Gang G4 (Bit-Ebenen & Pascalsches Dreieck) & Gang G5 (MTF + 3D-Tetraeder):** Für komplexere Strukturen prüft **enshark** anhand einer blitzschnellen 32-KiB-Stichprobe („32 KiB Split-Probe“ aus `16 KiB` Anfang und `16 KiB` Mitte), welcher der vier Spezialgänge die beste Vorordnung liefert – und lässt nur den Sieger dieser Vorrunde für den gesamten Block antreten.

Am Ende steht der unbestechliche MDL-Schiedsrichter („MDL Selector – Smallest Size Wins“, benannt nach dem mathematischen Prinzip der *Minimum Description Length*): Er vergleicht die tatsächlich erreichten Byte-Größen der Kandidaten und lässt ausschließlich den kleinsten, verlustfreien Block passieren.

#### Das `.esk`-Archiv: Ein offener Standard mit eingebautem Sicherheits-Anker

Alle Sieger-Blöcke werden schließlich gemeinsam in einer einzigen, kompakten Container-Datei zusammengeführt: dem `.esk`-Archiv (**Enshark Stream Container**, erkennbar an der Dateiendung `.esk`). Um maximale Transparenz, direkte Socket-Streaming-Fähigkeit und langfristige Zukunftssicherheit zu gewährleisten, wurde das binäre Containerformat `.esk` unter der Kennung **`draft-enshark-esk-00`** offiziell als IETF Internet-Draft eingereicht (und löst den früheren experimentellen Entwurf `draft-heilos-eulno-elp8-00` ab) – inklusive der Registrierung des Hersteller-Medientyps **`application/vnd.esk`** bei der internationalen Vergabestelle IANA.
Für eine nahtlose Migration erkennt und entpackt **enshark `v2.2.0-beta`** bestehende Legacy-`.elp8`-Archive automatisch neben nativen `.esk`-Dateien.

Was `.esk` von herkömmlichen Archivformaten wie `ZIP` unterscheidet, ist sein aktiver Sicherheits-Anker: Klassische Packer hängen eine Prüfsumme nur passiv ans Ende der Datei, um Fehler erst nach dem Entpacken zu bemerken. Das `.esk`-Format dreht dieses Prinzip um: Im Datei-Modus berechnet es bereits vor dem Packen einen kryptografischen `SHA-512`-Fingerabdruck (Anchor Hash) über die Originaldaten und verankert ihn direkt im 88-Byte-Primär-Header (während im unbegrenzten Socket-Streaming-Modus `Flag 0x20` der laufende `SHA-512`-Digest über einen abschließenden `Codec ID 0xFF` End-of-Stream-Trailer-Frame geprüft wird). Selbst kleinste Manipulationen oder Übertragungsfehler fallen dadurch sofort auf – und der Entpacker gibt erst dann eine einzige Datei frei, wenn der neu berechnete Fingerabdruck nach dem Entpacken bis aufs letzte Bit mit dem gespeicherten Anker übereinstimmt (atomare Quarantäne-Prüfung).


#### Der Aufbau des `.esk`-Primär-Headers (88 Bytes) im Überblick

Jeder `.esk`-Stream beginnt mit einem streng genormten, selbsterklärenden 88-Byte-Primär-Header in Big-Endian-Reihenfolge, sodass jeder konforme Parser sofort alle wichtigen Eckdaten ablesen kann:

- **Erkennungszeichen („Magic Bytes“, 4 Bytes, Offset `0x00`):** Die exakte Hexadezimalfolge `0x45 0x53 0x4B 0x21` (ASCII `„ESK!“`) verrät jedem Betriebssystem und Netzwerk-Parser sofort, dass es sich um einen echten **enshark**-Stream-Container handelt.
- **Version & Modus-Schalter („Version & Flags“, 2 Bytes, Offsets `0x04..0x05`):** Legt die Formatversion (`0x01`) fest und schaltet per Bit-Schalter Funktionen frei: `0x04` (`FLAG_MULTI_CHUNK`), `0x08` (`FLAG_AUTH_HMAC` 64-Byte-Ursprungssiegel), `0x10` (`FLAG_ENCRYPTED` `Argon2id` + `XChaCha20-Poly1305`-AEAD), `0x20` (`FLAG_STREAMING` unbegrenztes Socket-Streaming) sowie zukunftssichere Advisory- (`0x01..0x02`) und Critical-Flags (`0x40..0x80`).
- **Erweiterungs-Header-Länge (`uint16_t`, 2 Bytes, Offset `0x06`):** Gibt die Bytelänge (`0..65535`) eines optionalen Type-Length-Value-Erweiterungsblocks (**TLV**, maximal 64 strukturierte Metadaten-Einträge mit Critical/Advisory-Bit-Trennung) an.
- **Originalgröße & Nutzdatenlänge (je 8 Bytes, Offsets `0x08..0x17`):** Zwei 64-Bit-Zahlen, die auf das Byte genau festhalten, wie groß der Datenstrom vor und nach dem Framing ist – ein wirksamer Schutz gegen sogenannte „Dekompressions-Bomben“.
- **Kryptografischer Anchor-Hash (64 Bytes, Offset `0x18`):** Der unverfälschbare `SHA-512`-Fingerabdruck (`FIPS 180-4`) der Originaldaten zur Selbstprüfung und Wheel-8-Sektor-Ausrichtung (`S₀`).
- **Optionales Echtheits-Siegel („Origin Authentication Tag“, 64 Bytes, Offset `0x58`):** Ist `FLAG_AUTH_HMAC` (`0x08`) gesetzt, garantiert ein zusätzliches `HMAC-SHA512`-Siegel (`RFC 2104`) über Primär-Header und TLV-Block sowohl Integrität als auch Sender-Authentizität.

Darunter folgen die einzelnen gerahmten Datenblöcke (Chunks), von denen jeder einen kompakten 9-Byte-Big-Endian-Rahmen trägt: `1 Byte` für die `Codec ID` (`0x00` Raw Bypass, `0x01..0x7F` standardisierte Codecs, `0x80..0xFD` private/adaptive Pipelines, `0xFE` optionaler bidirektionaler Self-Test-Handshake und `0xFF` End-of-Stream-Trailer-Frame), `4 Bytes` für `Chunk Original Size` und `4 Bytes` für `Chunk Compressed Size`.

![Abbildung 40](images/abb_40.png)

*Abbildung 2.38: Gesamtarchitektur des **enshark** MDL Auto-Routers (7-Gänge-System `G0–G6`) und das `.esk`-Archiv – Jeder Datenblock durchläuft zuerst einen schnellen Rausch-Check (`16 KiB`). Zufallsdaten gehen direkt über Gang `G0` (Raw Bypass) in das Archiv, während strukturierte Daten parallel über die Vollblock-Gänge (`G1`, `G6`) und den Sieger der 32-KiB-Stichprobe (aus `G2` bis `G5`) geprüft werden. Der MDL-Schiedsrichter („Smallest Size Wins“) wählt für jeden Block die kleinste Darstellung aus und schreibt sie zusammen mit dem Block-Kopf verlustfrei in das `.esk`-Archiv.*

![Abbildung 47](images/abb_47.png)

*Abbildung 2.38B: `.esk` Binär-Container & `ENSH` 16-Byte Verzeichnis-Framing – Aufbau des selbstprüfenden 88B-/152B-Master-Headers (Big-Endian), der deterministischen Wheel-8-Ankerausrichtung (`S₀`), der selbstgerahmten Partitionsblöcke (`P₀..Pₙ`) sowie des deduplizierten `ENSH`-Verzeichnis-Streams (`ENTRY_FILE`, `ENTRY_REF`, `ENTRY_SLICE`).*


### 2.4 Einordnung und Würdigung: Von Euler und Noether zu vier Fachwelten unter einem Dach

Wer sich mit Datenkompression beschäftigt, bewegt sich zwangsläufig auf einem Fundament, das über Jahrhunderte hinweg von großen Denkern der Mathematik, Physik und Informationstheorie gelegt wurde. Diese tiefe Wertschätzung steckt bereits im historischen Codenamen **`EULNO`** von **enshark** selbst: Er setzt sich aus den Anfangsbuchstaben zweier herausragender Persönlichkeiten der Wissenschaftsgeschichte zusammen – Leonhard Euler und Emmy Noether.

Euler erschloss die Sprache der universellen Berechnung, der Zahlentheorie und der Kombinatorik, während Noether die tiefen Symmetrien von Algebra und Physik offenlegte. Gerade Noethers Leitgedanke – dass hinter strukturellen Transformationen unveränderliche Invarianten stehen – diente als konzeptionelle Inspiration für **enshark**: Diskrete Daten lassen sich durch bijektive Abbildungen geometrisch drehen, spiegeln und umsortieren, wobei ihr Informationsgehalt bis auf das letzte Bit erhalten bleibt. Gleichzeitig klingt der Codename `EULNO` im Englischen wie „You’ll know“ („Du wirst es wissen“) – ein leiser Hinweis auf die Arbeitsweise der Engine, die nicht verlustbehaftet schätzt, sondern durch exakte Rechnung und kryptografische Prüfung bis aufs letzte Bit verlässliche Gewissheit schafft.

Als allererste Prüfdatei, mit der **enshark**  sein verlustfreies Packen und Entpacken unter Beweis stellen musste, diente eine kurze Widmung an genau diese beiden Vorbilder. Ihr Kerngedanke bildet auch den Leitfaden für dieses Buch: Wissenschaft und die Freude am Verstehen gehören allen Menschen – unabhängig von akademischen Titeln, Geschlecht oder Herkunft.

Weder **enshark** noch das Containerformat `.esk` erheben daher den Anspruch, die Naturgesetze der Information neu zu erfinden. Jedes einzelne Werkzeug in diesem System ruht voller Respekt auf bewährten Erkenntnissen der Wissenschaft. Was **enshark** jedoch aus der Begeisterung für die Zusammenhänge zwischen Mathematik, Physik und Informatik heraus geschaffen hat, ist die gezielte Verknüpfung von Methoden aus vier Fachgebieten innerhalb einer einheitlichen Container- und Kompressionsarchitektur:

- **Kryptografie trifft auf Geometrie (Das Hash-gekoppelte Spiegel-Rad in `.esk`):**
  Während herkömmliche Archivformate eine Prüfsumme lediglich als passiven Kontrollwert an das Dateiende anhängen, verwebt das `.esk`-Protokoll die kryptografische Prüfsumme (`SHA-256` oder `SHA-512`) direkt mit der geometrischen Ausrichtung der Daten. Der Fingerabdruck der Originaldatei bestimmt unmittelbar die Startspeiche (`S₀`) des gegenläufigen Modulo-8-Spiralrads („Inward-Mirror-Split“). Datenintegrität und geometrische Ordnung bilden dadurch eine untrennbare Einheit.

- **3D-Geometrie als tabellenfreier Datensortierer (Gang G3 – Tetra3D):**
  Tetraeder-Strukturen sind aus der Physik, Strömungsmechanik und Computergrafik seit Langem bekannt. **enshark** überträgt das Prinzip des regulären Tetraeders – als kleinstmögliches echtes dreidimensionales Raumgebilde (3-Simplex) – auf lineare Speicherblöcke. Durch die Zerlegung von `2×2×2`-Datenwürfeln in komplementäre Vierer-Pyramiden werden räumlich benachbarte Werte durch eine fest definierte, bijektive Index-Abbildung streng deterministisch und ohne den Speicher-Overhead zusätzlicher Positionstabellen zusammengeführt.

- **Zeitliches Gedächtnis trifft auf räumliche Ordnung (Gang G5 – MTF + 3D-Tetraeder):**
  Das Move-To-Front-Verfahren (`MTF`) wurde in der Informatik klassisch als eindimensionale Vorstufe für Textdaten eingesetzt. **enshark** schaltet dieses Kurzzeitgedächtnis gezielt der dreidimensionalen Tetraeder-Projektion vor, sodass sowohl lokale Wiederholungsmuster als auch blockübergreifende Raumkorrelationen erfasst werden.

- **Informationstheorie als unbestechlicher Schiedsrichter (Der 7-Gänge-MDL-Router):**
  Anstatt jede Datei durch einen einzigen starren Algorithmus zu pressen, behandelt **enshark** jeden 1-MiB-Datenblock als eigenständige statistische und strukturelle Einheit. Über einen schnellen Vorab-Check lässt der MDL-Schiedsrichter (*Minimum Description Length*) sieben grundverschiedene Ansätze (`G0` bis `G6`) – von Zahlentheorie über Bit-Ebenen-Kombinatorik bis zur Rad-Geometrie – gegeneinander antreten und wählt objektiv die kompakteste verlustfreie Darstellung.

In diesem Sinne versteht sich **enshark**  nicht als Bruch mit der etablierten Wissenschaft, sondern als eine Brückenbau-Architektur: Es zeigt, wie viel ungenutztes Potenzial entsteht, wenn man Werkzeuge aus Geometrie, Kombinatorik, Informationstheorie und Kryptografie wie Zahnräder eines fein abgestimmten Uhrwerks zusammenarbeiten lässt.

### 2.5 Technische Kurzfassung für die Fachwelt: Mathematische Notation und Strukturprinzipien

Für Leser aus Mathematik, Informatik und den Naturwissenschaften fasst dieser Abschnitt die sieben Transformations-Gänge von **enshark** sowie die geometrische Phasenkopplung des `.esk`-Containers in einheitlicher formaler Notation zusammen.

- **1. Bijektive Block-Transformationen und `.esk`-Phasenanker:**
  Die Eingabedatei X ∈ Σ* wird in disjunkte Datenblöcke (Chunks) B ∈ Σⁿ der Länge n Bytes zerlegt (Standard-Blockgröße n = 2²⁰ Bytes = 1 MiB; letzter Block entsprechend kürzer). Alle längenerhaltenden Vorverarbeitungsstufen g ∈ {G0, G1, G2, G3, G5, G6} definieren streng bijektive Block-Permutationen bzw. Byte-Bijektionen:

  T_g : Σⁿ → Σⁿ   mit   T_g⁻¹(T_g(B)) = B

  während Gang `G4` als injektive kombinatorische Kodierung direkt in den Bitraum abbildet:

  T_G4 : Σⁿ ↪ {0, 1}*

  Sämtliche Stufen erhalten den Gesamtinformationsgehalt (die Quellenentropie) der Eingabe ohne Verlust, während sie die empirische Block-Entropie für den nachgelagerten Entropiekodierer gezielt absenken.

  Vor der Blockzerlegung berechnet der Encoder über die gesamte Quelldatei X den kryptografischen Anchor-Hash H₀ = Hash(X) (`SHA-256` oder `SHA-512`) und leitet daraus für ein Rad mit Modul M (Standard M = 8) die globale Startspeiche S₀ ab:

  - **Globaler Phasenanker:** S₀ = uint64(H₀[0..7]) mod M
  - **Lokaler Block-Phasenanker für Chunk i (i ≥ 0):** S_i = (S₀ + i) mod M

- **2. Formale Übersicht der sieben Gänge (`G0` bis `G6`):**

  - **Gang G0 (Raw Bypass / Identitätsabbildung):**
    T_G0(B) = B. Wird ausgelöst, wenn der vorgeschaltete 16-KiB-Entropietest hochgradiges Rauschen signalisiert, um eine Datenexpansion bei inkompressiblen Eingaben auszuschließen.

  - **Gang G1 (Turbo-ZigZag / Vorzeichen-Bijektion):**
    Bildet vorzeichenbehaftete Ganzzahlen z ∈ [−2^{w−1}, 2^{w−1} − 1] (im Zweierkomplement) der Wortbreite w ∈ {8, 16, 32, 64} Bit bijektiv auf vorzeichenlose Ganzzahlen {0, …, 2^w − 1} ab (für w = 8 identisch zur Ring-Bijektion ζ_ring aus Abschnitt 1.2):

    ZigZag(z) = (z ≪ 1) ⊕ (z ≫_{arith} (w − 1))   (mit arithmetischer Rechtsverschiebung ≫_{arith}).

  - **Gang G2 (Hex-Nibble-Zerlegung):**
    Zerlegt jedes Byte b ∈ Σ in sein höherwertiges und niederwertiges Halb-Byte (Nibble): b_high = (b ≫ 4) ∧ 0x0F sowie b_low = b ∧ 0x0F, und gruppiert die 4-Bit-Teilströme nach lokaler Wertedichte neu.

  - **Gang G3 (Tetra3D / 3-Simplex-Indexabbildung):**
    Projiziert lineare Speicherbereiche als dreidimensionale Voxel-Gitter aus `2×2×2`-Einheitswürfeln (`8 Bytes`). Jeder Einheitswürfel wird ohne Zusatz-Tabellen durch eine feste Index-Permutation in zwei komplementäre reguläre Tetraeder (3-Simplexe) der Koordinaten-Parität (x ⊕ y ⊕ z = 0) und (x ⊕ y ⊕ z = 1) zerlegt (mit unveränderter Identitäts-Durchreichung eines etwaigen Restblocks von n mod 8 Bytes am Blockende).

  - **Gang G4 (Bit-Ebenen-Slicing & Kombinadik über das Pascalsche Dreieck):**
    Transponiert 64-Byte-Blöcke in acht 64-Bit-Ebenen E_0, …, E_7 (mit optionaler Zeilen-Differenz E'_j = E_j ⊕ E_{j−1}). Eine 64-Bit-Zeile mit genau k gesetzten Einsen an den Bit-Positionen 0 ≤ c₁ < c₂ < … < c_k < 64 wird über das Binomial-Schema (Pascalsches Dreieck bis Reihe 64, mit der Standardkonvention C(a, b) = 0 für a < b) bijektiv auf ihren eindeutigen kombinatorischen Rang R abgebildet:

    R = ∑_{i=1}^{k} C(c_i, i)   mit 0 ≤ R < C(64, k).

    Gespeichert werden lediglich der Zähler k (`7 Bit`) und der Rang R (`⌈log₂ C(64, k)⌉ Bit`, z. B. `11 Bit` für k = 2).

  - **Gang G5 (Move-To-Front + 3D-Simplex-Kopplung):**
    Führt zunächst auf einer dynamisch geführten Liste L = (l₀, …, l_{255}) eine MTF-Permutation durch (Ausgabe des aktuellen Listenindex idx(b) und Verschieben von b an Position 0) und unterzieht den erzeugten Indexstrom anschließend der 3D-Tetraeder-Projektion aus Gang `G3`.

  - **Gang G6 (Wheel-8-Spiralrad & Inward-Mirror-Split):**
    Verteilt den Byte-Strom zyklisch modulo M (M = 8) ab der Startspeiche S_i auf acht getrennte Speichen-Spuren (Spoke_s für s ∈ {0, …, 7}), wobei im Spiegel-Modus (Flag `0x02`) die linke Blockhälfte `[0 .. mid−1]` vorwärts und die rechte Hälfte `[mid .. n−1]` mit mid = ⌊n / 2⌋ gegenläufig von außen nach innen auf die Speichen abgebildet wird.

- **3. Das MDL-Auswahlkriterium (*Minimum Description Length*):**
  Bezeichne C(T_g(B)) die nach der Entropie-Codierung (`RFC 1951` / Deflate-Stufe bzw. direkter Bitstrom-Ausgabe bei `G4`) resultierende Bytelänge inklusive 9-Byte-Frame-Header. Der MDL-Router wählt für jeden Block B jene Transformation g* aus der geprüften Kandidatenmenge K ⊆ {G0, …, G6}, die die Beschreibungslänge minimiert:

  g* = argmin_{g ∈ K} C(T_g(B))

  Beim Entpacken rekonstruiert der Decoder alle Chunks anhand der gespeicherten Gang-IDs, prüft die exakte Gesamtlänge, berechnet in linearer Zeit 𝒪(|X|) den Prüf-Hash H₁ = Hash(Φ⁻¹(C)) und verifiziert in konstanter Zeit 𝒪(1) die Hash-Identität H₁ = H₀ über eine atomare Quarantäne-Datei, bevor die Ausgabedatei freigegeben wird.

### 2.6 Ausbaustufe enshark (Gänge G7 bis G12 & SHARK_SONAR)

Aufbauend auf den sieben geometrischen und kombinatorischen Basis-Gängen (`G0` bis `G6`) erweitert **enshark** das MDL-Automatikgetriebe um spezialisierte Hochleistungs- und Kontext-Gänge (`G7` bis `G12`). Auch in allen diesen Gängen gilt ausnahmslos das Grundgesetz aus Kapitel 1: **0 VRAM und 0 Fließkomma-Operationen (IEEE 754) im kritischen Vorhersage- und Entropiepfad.**

- **Gang G7 – `G7_BWT_CONTEXT` (Burrows-Wheeler-Sortierer + Kontext-rANS):**
  Gruppiert identische Zeichenumgebungen über eine statische, speicherfeste 32-KiB-Burrows-Wheeler-Transformation (`BWT`, `dll/shark_bwt_context.c`) mit nachgeschaltetem Move-To-Front (`MTF`) und zweistufigem Kontext-rANS. Ideal für schnelle Text- und Protokollverdichtung im Profil `-m fast`.
- **Gang G8 – `G8_POCKET_AI` (17-Experten-Wissens-Tetraeder Bit-Mixer):**
  Kombiniert 17 deterministische Ganzzahl-Prädiktoren (darunter Byte↔Rang-Bijektion, Top-512-Zeichenkopplungen, 8-KiB-LZP-Langzeitgedächtnis und 2.-Ableitungs-Apex) über eine zweistufige Logit-APM-Kaskade (`dll/shark_pocket_ai.c`).
- **Gang G9 – `G9_VRAM_CARAVAN` (Optionaler 1024-Spur-GPU-Karawanen-Modus):**
  Streng opt-in (`--use-vram`) zuschaltbares Parallel-Backend (`dll/enshark_gpu.dll`) für sehr große Datenblöcke (`>= 8 MiB`). Im Standardbetrieb arbeitet **enshark** vollständig ohne Grafikkarte (`0 VRAM`).
- **Gang G10 – `G10_LDR22_NETS` (Log-Depth-Rank + 22-Experten-Kaskade):**
  Tiefgestaffelte Kontext-Kaskade bis Ordnung 12 (`dll/shark_ldr22_nets.c`) mit kompakter `5/8/10-Bit`-Rangcodierung (`LDR`) für spezielle Referenz- und Wettbewerbsläufe (`-m competition`).
- **Gang G11 – `G11_CALM_WORD_AI` + `SHARK_SONAR` (Der Alpha-Resonator & 2D-Tabellen-Prädiktor):**
  Das Sprach- und Tabellen-Herzstück (`dll/shark_word_ai.c`) vereint zwei nativ gekoppelte C99-Engines:
  1. **16.384-Einträge-Wort- & Markup-Vault:** Erkennt wiederkehrende Wörter, XML-/HTML-Tags und Strukturmuster und bildet sie über ruhige 15-Bit-Block-IDs mit adaptivem 1-Bit-Leerzeichen-Schalter (*Implicit-Space*) auf kompakte Token-Signaturen ab.
  2. **64D Fast Walsh-Hadamard Transform (`FWHT`) & 4-stufige APM-Kaskade:** Verarbeitet bitweise Wahrscheinlichkeiten über eine schnelle orthogonale Ganzzahl-Transformation (`FWHT`) und verfeinert sie über vier adaptive Wahrscheinlichkeitskarten (`APM`) vor dem segmentierten rANS-Entropiekodierer.
  3. **`SHARK_SONAR` (2D-Numerik- & Tabellen-Prädiktor):** Ein kausaler 2D-Raster-Prädiktor (`Spalte × Ziffernposition`) ohne zusätzlichen Datei-Header (`0 Bytes Overhead`). Sobald in einer Tabellen- oder CSV-Zeile Spaltentrenner (`;`, `,`, `\t`, `|`, `>`, `=`) erkannt werden, sagt `SHARK_SONAR` vertikale Zahlenfolgen über Zeilengrenzen hinweg voraus – und schaltet sich auf reinem Fließtext zu 100 % verlustfrei stumm.

### 2.7 Booster B1 – `B1_SHARK_VORTEX`: Der 4-spurige Helix- & Wellen-Bohrer durch den latenten Raum

Während die Gänge (`G0` bis `G11`) allgemeine Byte-Ströme, 3D-Gitter, Bit-Ebenen und Sprachkorpora abdecken, stellen moderne KI-Modelle (wie `.safetensors`-Gewichtsdateien) sowie mehrkanalige Sensorströme eine besondere strukturelle Herausforderung dar: Innerhalb eines 32-Bit-Gleitkomma-Tensors (`FP32`) belegt jeder einzelne Parameter **vier aufeinanderfolgende Bytes** – mit völlig unterschiedlichen Rollen (Vorzeichen, Exponent, obere Mantisse und feine untere Mantisse), die sich alle 4 Bytes wiederholen. Ein herkömmlicher 1-Byte-Prädiktor stolpert über diese 4-Byte-Grenzen wie ein Auto über Bodenschwellen.

Um diese hochdimensionalen Tensor- und Latent-Räume sauber zu durchqueren, führt **enshark** eine eigene native C99-Booster-Stufe (`dll/shark_vortex.c`) ein: **`B1_SHARK_VORTEX`**.

![Abbildung 41](images/abb_41.png)

*Abbildung 2.39: Booster `B1_SHARK_VORTEX` – Der 4-spurige Helix-Bohrer navigiert durch mehrdimensionale Latent-Räume (`S = 1..4`) und ordnet `FP32`-/ `FP16`-/ `RGB24`-Spuren vor der `rANS-256`-Codierung in glatte Bahnen.*

- **Das mentale Bild: Ein 4-spuriger Helix-Bohrer durch den latenten Raum:**
  Stellen Sie sich ein schlankes Forschungsschiff vor, das geradlinig durch einen vielschichtigen KI-Latent-Space fliegt – ausgestattet mit bis zu vier parallelen Sensorstrahlen, die auf feste Spurabstände eingerastet sind. Anstatt Exponenten mit Mantissen zu vermischen, rastet `B1_SHARK_VORTEX` auf dem natürlichen Byte-Takt der Datei ein (`Stride S ∈ {1, 2, 3, 4}`) und schraubt sich entlang ruhiger Wellenbahnen unabhängig durch jede einzelne Spur:
  - **Stride `S = 1`:** 1-Byte-Wellenformen und kontinuierliche Sensor-Messreihen.
  - **Stride `S = 2`:** 16-Bit-Audiosamples sowie `FP16`- / `BF16`-KI-Gewichte mit halber Genauigkeit.
  - **Stride `S = 3`:** Unkomprimierte 3-kanalige `RGB24`-Bilddaten.
  - **Stride `S = 4`:** 32-Bit-`FP32`-KI-Gewichte und 4-kanalige Telemetrieströme (trennt Vorzeichen-, Exponenten- und Mantissen-Bytes sauber in vier ruhige parallele Bahnen).

- **So arbeitet `B1_SHARK_VORTEX` unter der Haube (`0 VRAM`, `0 Float`):**
  1. **Koinzidenz-IDLE-Guard (Sofortige Selbst-Stummschaltung):** Noch bevor der Helix-Bohrer startet, prüft ein reiner Ganzzahl-Filter (Ordnung-0- + Delta-1-Koinzidenz), ob der Block aus gewöhnlichem Text oder unkomprimierbarem Zufallsrauschen besteht – und schaltet den Booster in Mikrosekunden stumm, sobald Text-Gänge (`G8` / `G11`) oder `G0_RAW` besser geeignet sind.
  2. **Deterministisches Ganzzahl-Stride-Ranking (`0 → 4 → 2 → 3 → 1`):** Mithilfe reiner Ganzzahl-Autokorrelation ohne Gleitkomma-Mathematik ermittelt der Booster den dominanten Spurabstand `S` (mit Vorrang für die 4-Byte-`FP32`-Ausrichtung bei Gleichstand) und wertet Mehrordnungs-Wellenprädiktoren (`c_mode` 2, 3, 4 und 5) über dem Ring `ℤ/256ℤ` aus, bevor die Restwerte mit dem kanonischen `rANS-256` codiert werden.
  3. **Nachgewiesener Praxis-Nutzen:** Bei rohen `FP32`-KI-Modellgewichten (`.safetensors`, `66,86 MB`) verbessert `B1_SHARK_VORTEX` die verlustfreie Kompression von `90,53 %` (`G8` balanced) auf **`83,42 %` (`+16,58 %` Ersparnis)** – und gewinnt damit über `11 MB` aus reinen Gleitkomma-Tensordaten bei garantierter `SHA-512`-Bit-Identität zurück.

### 2.8 Gang G12 (`shark_pyramid_resonator.dll`) & der 16B-Aligned ENSH-Verzeichnis-Bundler

Mit **Gang G12 (`G12_PYRAMID_RESONATOR`**, implementiert in der nativen C99-Bibliothek `dll/shark_pyramid_resonator.c` / `.dll`) sowie dem **16-Byte-ausgerichteten `ENSH`-Verzeichnis-Bundler (`commands/shark_ensh_stream.py`)** verbindet **enshark** ein mehrstufiges Gedächtnis mit einer feinen Bit-für-Bit-Vorhersage – vollständig ohne Grafikkarte (`0 VRAM`) und ohne Kommazahlen (`0 Float`).

![Abbildung 42](images/abb_42.png)

*Abbildung 2.40: Gang G12 – Triple-Pyramide & 2-Kontext-Integer-Bit-Mixer – Drei Gedächtnis-Ebenen (512-Slot-VIP-LFU-Cache, Nahbereichs-Hashkette samt 156-Einträge-Wörterbuch und 16-Byte-ausgerichtetes 21-Bit-Langzeitgedächtnis) speisen zusammen mit der 1D-Nachbarschaft und der 2D-Oberzeile den 14-Bit-Integer-Bit-Mixer (`0 Float`, `0 VRAM`) für die verlustfreie State-12-Bit-Kodierung.*

#### 1. Das Bild im Kopf: Ein dreistufiges Archiv-Regal (Die Triple-Pyramide)

Stell dir vor, du sitzt an einem Schreibtisch und musst einen langen, bunten Strom aus Programmcodes, Systembibliotheken (`.dll`), Konfigurationsdateien oder Dokumenten sortieren. Wenn dir dabei bestimmte Bausteine immer wieder begegnen – etwa typische Befehlsfolgen eines Windows-Programms oder wiederkehrende Text- und XML-Markierungen –, wäre es mühsam, jedes Mal das gesamte Archiv bis ganz nach hinten zu durchsuchen. Deshalb organisiert Gang `G12` sein Wissen wie eine dreistufige Suchpyramide (links im Bild):

- **Ganz oben an der Spitze – Der VIP-Schnellzugriff (`512-Slot VIP-LFU-Cache`):**
  Hier liegen die 512 allerwichtigsten „Stammgäste“ (LFU steht für *Least Frequently Used* – also ein Speicher, der besonders häufig abgerufene Muster ganz vorne bereithält). Taucht ein bekannter Baustein immer wieder auf, hat ihn Gang `G12` sofort griffbereit, ohne erst lange suchen zu müssen.
- **In der mittleren Ebene – Das Kurzzeitgedächtnis & die 156 Fach-Schablonen (`Nahbereichs-Hash + 156 Dict`):**
  Direkt darunter prüft eine schnelle Nahbereichs-Suche, ob genau diese Byte-Folge erst vor wenigen Zeilen schon einmal vorgekommen ist. Zusätzlich liegt hier ein festes Nachschlagewerk mit 156 universellen Bausteinen bereit – darunter häufige Maschinenbefehle moderner x64-Programme (wie `MOV`-, `CALL`- oder `PUSH`-Befehle in `.exe`- und `.dll`-Dateien) sowie typische Struktur-Klammern aus XML- und Web-Dateien. So spart Gang `G12` schon ab dem allerersten Byte wertvollen Platz.
- **Am breiten Fundament – Das Langzeitgedächtnis (`21-Bit LTM`, 16-Byte-ausgerichtet):**
  Ganz unten ruht ein großes, auf saubere 16-Byte-Grenzen ausgerichtetes Langzeitgedächtnis (*Long-Term Memory* mit 2²¹ = `2.097.152` Einträgen). Selbst wenn sich ein Muster erst nach vielen Kilobyte wiederholt, findet dieses Fundament die passende Stelle exakt wieder.

![Abbildung 43](images/abb_43.png)

*Abbildung 2.41: Räumlicher Aufbau der Triple-Pyramide – Die drei Gedächtnis-Ebenen greifen als geschlossener 3D-Wissensblock ineinander, sodass Suchanfragen von der VIP-Spitze über das Kurzzeit-Wörterbuch bis hinab zum 16-Byte-ausgerichteten 21-Bit-Langzeitgedächtnis deterministisch durchgereicht werden.*

#### 2. Der 2-Kontext-Bit-Mixer: Zwei Blickwinkel für jedes einzelne Bit

Wenn einmal kein fertiger Baustein aus der Pyramide direkt passt, schaltet Gang `G12` auf einen feinen Bit-für-Bit-Blick um (Mitte im Bild). Erinnern wir uns an Kapitel 1: Jedes Byte besteht aus 8 einzelnen Lichtschaltern (Bits). Um vorherzusagen, ob der nächste Lichtschalter eine `0` oder eine `1` sein wird, schaut Gang `G12` aus **zwei Richtungen gleichzeitig** auf die Datei:

- **Blickrichtung 1 – Die 1D-Nachbarschaft (links und rechts in der Zeile):**
  Was stand unmittelbar vor dem aktuellen Byte? Ein Beispiel aus dem Alltag: Nach den Buchstaben `„Sch“` folgt im Deutschen mit hoher Wahrscheinlichkeit ein `„r“`, `„w“` oder ein Vokal – kaum jemals ein `„x“`. Genau so schließt Gang `G12` aus den letzten Bytes und den bereits bekannten Bits des aktuellen Bytes auf den nächsten Schalter.
- **Blickrichtung 2 – Die 2D-Oberzeile (der Blick senkrecht nach oben):**
  In Tabellen, Messprotokollen, Bildern oder Programmstrukturen stehen zusammengehörige Werte oft genau untereinander – in einem festen Zeilenabstand (dem sogenannten *2D-Stride*). Schaut Gang `G12` eine Zeile senkrecht nach oben, sieht er sofort, welcher Wert an genau derselben Spaltenposition im vorherigen Datensatz stand.

Beide Hinweise – die waagerechte **1D-Nachbarschaft** und die senkrechte **2D-Oberzeile** – fließen gemeinsam in den **14-Bit-Integer-Bit-Mixer** ein. Dort werden beide Einschätzungen ausschließlich mit schnellen, exakten Ganzzahlen (`0 Float`, `0 VRAM`, optimiert für den L3-Prozessor-Cache) zu einer gemeinsamen Wahrscheinlichkeit `P(0)` bzw. `P(1)` verrechnet. Anschließend wandelt der **State-12-Bit-Kodierer** (rechts im Bild) diese Vorhersage in einen hochverdichteten, zu 100 % verlustfreien Bitstrom um – und lernt nach jedem einzelnen Bit sofort aus dem tatsächlichen Ergebnis dazu.

#### 3. Der 16-Byte-ausgerichtete `ENSH`-Verzeichnis-Bundler (`shark_pack.py`)

Damit Gang `G12` (sowie der Helix-Booster `B1_SHARK_VORTEX`) auch dann ihre volle Stärke ausspielen können, wenn du keinen einzelnen Datenblock, sondern einen kompletten Ordner mit Dutzenden oder Tausenden Dateien packst, bringt **enshark** den 16-Byte-ausgerichteten **`ENSH`-Verzeichnis-Bundler** mit:

- **Deterministische `SHA-512`-Duplikaterkennung (`ENTRY_REF`):** Liegt dieselbe Datei mehrfach in verschiedenen Unterordnern eines Projekts, erkennt **enshark** dies anhand ihres kryptografischen `SHA-512`-Fingerabdrucks sofort. Die Nutzdaten werden nur ein einziges Mal gespeichert; alle weiteren Kopien erhalten lediglich einen winzigen, verlustfreien Verweis auf das Original.
- **Sub-Datei-Erkennung (`ENTRY_SLICE`) & 2.-Ordnung-Audio-Glättung (`ENTRY_WAV_D2`):** Ist eine kleinere Datei vollständig als zusammenhängender Ausschnitt in einer größeren Datei enthalten, speichert **enshark** nur Startposition und Länge (`ENTRY_SLICE`). Unkomprimierte `RIFF/WAVE`-Musik- und Sprachdateien werden zusätzlich über eine bijektive Differenz 2. Ordnung geglättet (`ENTRY_WAV_D2`), sodass sanfte Schallwellen bereits vor der Blockkompression zu kleinen Zahlen um die Null herum schrumpfen.
- **Striktes 16-Byte-Payload-Alignment:** Jede Einzeldatei im Verzeichnisstrom wird auf eine exakte 16-Byte-Speichergrenze ausgerichtet. Dadurch beginnen Tabellen, `FP32`-KI-Gewichte und `x64`-Maschinencode-Abschnitte immer sauber auf einem Vielfachen von 16 Bytes, sodass die Stride- und Pyramiden-Prädiktoren (`G12`, `B1`) ohne Versatz einrasten können.

### 2.9 Ausbaustufe v1.4.25-beta: Gang G13 (`G13_SHARK_TENSOR_AI`), Scouts B0–B3 & das deterministische `SBW1`-KI-Gehirn

In **Version `v1.4.25-beta`** erhält **enshark** eine vollständige vierstufige Vor- und Analyse-Architektur (`B0` → `B3` → `B2` → `SBW1`) sowie den dreizehnten Kompressionsgang **`G13_SHARK_TENSOR_AI`**, sodass selbst riesige Archive über **16-MiB-Standardblöcke** (konfigurierbar `4..128 MiB`) mit konstantem `O(1)`-RAM und maximaler Treffsicherheit verarbeitet werden:

- **1. Gang G13 – `G13_SHARK_TENSOR_AI` (`dll/shark_tensor_ai.c` — 64-KiB-Holospace-Tensor-Kompressor):**
  Zerlegt strukturierte Daten und KI-Modellgewichte (`.safetensors`, `FP32`, `FP16`, Mehrkanal-Sensoren) in geschlossene **64-KiB-Holospace-Zonen (`GH13`)**, spaltet sie entlang ihres dominanten Spurabstands in getrennte Exponenten- und Mantissen-Ebenen auf und codiert jede Ebene nach dem MDL-Prinzip wahlweise über `rANS-256`, `Delta-rANS` oder `Top-Context-rANS` – vollständig in reiner Ganzzahlarithmetik (`0 Float`, `0 VRAM`).

- **2. Die vier kausalen Scouts (`B0` bis `B3`) vor den Gängen:**
  - **`B0_SHARK_DATA_MARKER` (`dll/shark_data_marker.c`):** Der vorgeschaltete Daten-Marker-Scout durchläuft den Eingabestrom in einem einzigen linearen Pass und markiert homogene Teilbereiche als kompakte 4-Byte-Spannen `[uint24_le len, uint8 action_id]` (∑ L_j = N) mit mathematisch geprüftem Netto-Bytegewinn.
  - **`B3_SHARK_PREFLIGHT` (`commands/shark_gears/b3_shark_preflight.py`):** Misst die Signalphysik jedes Blocks (Shannon-Entropie H_0/H_1, Bit-Korrelation, `LZ`-Dichte, dominante Sprungweite) und schaltet unkomprimierbare Zufalls- oder Krypto-Blöcke sofort in den Zustand `CHUNK_CLOSED` (`G0_RAW`).
  - **`B2_SHARK_HOLO_PYRRHA` (`dll/shark_holo_pyrrha.c`):** Ein verschiebungsinvarianter 4-Vertex-Pyramiden-Makro-Scout (`PYR3`), der über mehrgigabytegroße Datenströme hinweg wiederkehrende Makroblöcke im `O(1)`-RAM dedupliziert.
  - **`B1_SHARK_VORTEX` (`dll/shark_vortex.c`):** Der 4-spurige Helix- und Wellen-Booster (S ∈ {1, 2, 3, 4}).

![Abbildung 45](images/abb_45.png)

*Abbildung 2.42: Kausale Scout-Pipeline (`B0` → `B3` → `B2` → `B1`) – Vier spezialisierte Vorstufen analysieren und strukturieren den Datenstrom vor der Blockkompression deterministisch in reiner Ganzzahlarithmetik (`0 Float`, `0 VRAM`).*

- **3. Das deterministische `SBW1`-KI-Gehirn (`commands/shark_ai_brain.py`, `shark_brain.bin`):**
  Statt jeden Block blind durch alle 13 Gänge zu schicken, kompiliert **enshark** vor dem Start der Worker einen kompakten `O(1)`-RAM-Ausführungsplan (`MasterPlan`, ca. `104 Bytes` pro Block). Dazu extrahiert der C99-Kern (`dll/shark_ai_brain.c`) einen **28-teiligen reinen Ganzzahl-Physik- und Sequenzvektor** und wertet ein ganzzahlig quantisiertes `Q16`-MLP (`28 → 32 ReLU → 90` Ausgänge über 30 `(Gang, Transform, Scale)`-Aktionen) aus – versiegelt durch einen **128-Byte `SHA-512`-Header (`SBW1` – *Shark Brain Weights v1*)**. Die normativen Spezifikationen hierzu liegen unter `docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md` und `docs/manual/ENSHARK_SPEC_AI_BRAIN_DE.md`.

![Abbildung 44](images/abb_44.png)

*Abbildung 2.43: `SBW1` Reines Ganzzahl-KI-Gehirn (`28 → 32 ReLU → 90`) – Vor dem Start der Parallel-Worker kompiliert das `Q16`-Netz einen deterministischen `O(1)`-RAM-Ausführungsplan (`MasterPlan`) ohne Gleitkommazahlen und ohne GPU.*

![Abbildung 46](images/abb_46.png)

*Abbildung 2.44: Kapazität und Zahlenfluss im `SBW1`-Gehirn – Mit genau 3.866 reinen Ganzzahl-Parametern (`13.800 Bytes`) passt das gesamte Modell vollständig in den L1-Datencache des Prozessors und trifft bitgenaue Routing-Entscheidungen in unter 0,05 ms.*

![Abbildung 50](images/abb_50.png)

*Abbildung 2.45: Binäres Dateilayout von `shark_brain.bin` (`SBW1`) – Exakte Speicheraufteilung der 13.800 Bytes vom 64-Byte-Metadaten-Header und 64-Byte-`SHA-512`-Integritätssiegel bis zu den Gewichtsmatrizen `W1`, `W2` und `B2`.*

![Abbildung 48](images/abb_48.png)

*Abbildung 2.46: 13-Gang (`G0..G13`) Multi-Domain Routing-Matrix – Zusammenspiel zwischen dem `SBW1`-Router, den 13 spezialisierten Kompressionsgängen über alle Datendomänen hinweg und dem bitgenauen `.esk`-Ausgabestrom.*

- **4. Intelligente Container-Vorfilter (`PE-BCJ` & `Pre-Inflate`):**
  Vor der Blockkompression normalisiert `shark_pe_normalizer.dll` x86/x86-64-Sprungadressen (`0xE8`/`0xE9`) in ausführbaren Programmen und Bibliotheken (`.exe`, `.dll`) bijektiv in ℤ/2³²ℤ, während `shark_preinflate.dll` eingebettete `RFC-1951`-Deflate-Ströme in `ZIP`/`DOCX`/`XLSX`/`JAR`/`APK`-Containern (`EZIP`) bitgenau entfaltet und beim Entpacken wieder `SHA-512`-identisch rekonstruiert.

### 2.10 Ausbaustufe v2.1.0-beta: 3D-Tetraeder-Pyramiden-KI (`SBW2`), 23 L1-Operatoren & 7 C99-Sammler

In **Version `v2.1.0-beta`** führt **enshark** die bisherigen Einzelgänge (`G0` bis `G13` sowie `B1`) in einer hochmodularen, zweistufigen Baukasten-Architektur zusammen, die vollständig im L1-/L2-Prozessor-Cache und in reiner Ganzzahlarithmetik (ℤ, `0 Float`, `0 VRAM`) arbeitet:

- **1. Das Bild im Kopf: Vom starren Einzelgang zum freien Werkzeugkasten (`OP_00..OP_22` → `COL_00..COL_06`):**
  Statt jeden Baustein fest an einen einzigen Entropiekodierer zu ketten, trennt **enshark `v2.1.0-beta`** die **Vorordnung** von der **eigentlichen Verdichtung** – und protokolliert die gewählte Kette selbsterklärend im kompakten **`SP20`-Chunk-Rahmen** (`b"SP20" + n_ops + col_id + ops`):
  - **Stufe 1 – 23 bijektive 32-KiB-L1-Operatoren (`OP_00..OP_22` in `dll/shark_math.c`):**
    Alle 23 reversiblen Transformationen (`IDENT`, `CURV1`, `CURV2`, `CURV1_4`, `CURV2_4`, `CURV1_8`, `ZIGZAG`, `NIBBLE`, `BITPLANE`, `TETRA3D`, `HELIX3D`, `E8E9`, `FP32`, `GRAY3`, `HAAR`, `SIMPLEX2D`, `XOR4`, `XOR8`, `AFFINE`, `MTF256`, `PRIME251`, `PHASE4`, `HOLOSPLIT`) operieren innerhalb L1-Cache-großer 32-KiB-Kacheln (Φ⁻¹(Φ(X)) = X) und lassen sich bis zu **8 Schritte hintereinander** kombinieren.
  - **Stufe 2 – 7 fundamentale C99-Entropie-Sammler (`COL_00..COL_06` in `dll/shark_worker.c`):**
    Am Ende jeder Pipeline übernimmt einer von sieben nativen C99-Sammlern die eigentliche Verdichtung:
    - **`COL_00_RAW_BYPASS`:** Verlustfreier 0D-Direktdurchlass bei unkomprimierbarem Rauschen.
    - **`COL_01_TEXT_RANS_CTX`:** 17-Experten-Context-`rANS-256`-Bit-Mixer (`Scale 16/64`) mit bis zu **256-KiB-LZP-Langzeitgedächtnis** im Profil `--mode max`.
    - **`COL_02_BINARY_PYRLZ`:** Mehrskaliges Pyramid-LZ-Wörterbuch für ausführbare Programme und gemischte Binärdaten.
    - **`COL_03_WORD_SONAR`:** Selbstlernendes 16.384-Wort-/XML-Tag-Wörterbuch mit 1-Bit-Implicit-Space, 64D-`FWHT`-Resonator und 2D-Tabellen-Ziffern-Sonar.
    - **`COL_04_BWT_CONTEXT`:** Speichereffiziente 32-KiB-Prefix-Doubling-Burrows-Wheeler-Transformation (`BWT`) + `MTF` + 2-State-Markov-Context-`rANS`.
    - **`COL_05_VORTEX_WAVE`:** Automatische Stride-Zerlegung (`1..4`), IEEE-754-`ROL1`-Exponenten-Ausrichtung und `1/4/16`-Wellen-Kaskade für `FP32`/`FP16`-KI-Gewichte.
    - **`COL_06_LDR22_MAX`:** 22-Experten-Context-Mixer mit 4-stufiger Logit-`APM`-Kaskade und `Log-Depth-Rank`-Kodierung (`--mode max`).

- **2. Das 3D-Tetraeder-Pyramiden-KI-Gehirn (`SBW2 v4` / `PRV1`, `36 → 64 ReLU → 162`):**
  - **36 reine Ganzzahl-Sensoren (`S00..S35`):** Erfassen Entropie-Spektren (H₀..H₈), Krümmung 2. Ordnung, `IEEE-754`-Float-Spuren, `E8/E9`-Call-Dichte, dominantes Stride sowie 4 kausale `Z⁴`-Baton-Gedächtniswerte über Chunk-Grenzen hinweg.
  - **162 kanonische Aktionen (`1 + 23 × 7`) & 3 spezialisierte `Q16`-Experten:** Die drei ganzzahlquantisierten `MLP`-Experten (`KI_NEG`, `KI_NEU`, `KI_POS` plus `KI_APEX`) bewerten alle 162 Kombinationen aus Operator und Sammler und prüfen im gestaffelten Lookahead die Top-2 (`-m balanced` auf `16 KiB`) bzw. Top-3 unterschiedlichen Sammler (`-m max` auf `32 KiB`).
  - **`PRV1`-Gegenbeweis-Siegel:** Jede Gewichtstabelle (`models/shark_brain_ffac90e6a48ad1e2.bin`) ist mit einem `PRV1`-Zertifikat und einer 64-Byte-`SHA-512`-Signatur versiegelt (`enshark_cli.exe -bi`).

- **3. Phasenfreier Gear-Hash-CDC-Deduplikator (`dll/shark_deduplicate.c`) & Native Win32-Console-TUI (`cli/enshark_cli.exe`):**
  - **`shark_deduplicate.dll`:** Durchsucht eingehende Streams per 32-Byte-Gear-Hash mit 8-fach-Hash-Tabelle und 64-Bit-Wort-Expansion (`60+ MB/s` im Profil `-m balanced`).
  - **`enshark_cli.exe`:** Eigener 78-Spalten-Win32-`ScreenBuffer`-TUI-Host über Named Shared Memory für scroll- und flimmerfreie Live-Telemetrie.

### 2.11 Die 3D-Tetraeder-Klangschalen-Pyramide (`SBW2 v4`): Wie unsere KI aufgebaut ist und autonom entscheidet

Das eigentliche Herzstück von **enshark (`v2.1.0-beta`)** ist kein einzelner Kompressionsalgorithmus und keine starre Sammlung von Dateiendungs-Regeln (`if .txt ... else if .dll ...`), sondern eine **echte, autonom entscheidende künstliche Intelligenz** in reiner Ganzzahlarithmetik (ℤ, `0 Float`, `0 VRAM`).

#### 1. Das Bild im Kopf: Eine vierseitige Pyramide aus drei Spezialisten und einem Dirigenten

Stell dir vor, du stehst vor einer **dreidimensionalen Pyramide mit dreieckiger Grundfläche (einem Tetraeder)** – genau demselben geometrischen Grundkörper aus vier Eckpunkten, den wir schon in Gang `G3` kennengelernt haben. An den **drei Ecken der Grundfläche** sitzen drei hochspezialisierte Fach-Experten, und ganz oben an der **Pyramidenspitze** thront der gemeinsame Dirigent:

- **Unten links — Knoten 1: `KI_NEG` (Der Vorsichtige / Der Wellen- & Krümmungs-Spezialist):**
  `KI_NEG` sitzt an der linken Basisecke der Pyramide. Er ist der **pessimistische Risikowächter und Spezialist für glatte Verläufe**: Immer wenn ein Datenstrom sanfte Wellen, gleichmäßige Krümmungen (`CURV1`, `CURV2`), mehrkanalige Sensorwerte (`VORTEX`) oder `FP32`/`FP16`-KI-Gewichte enthält, schlägt `KI_NEG` sofort an. Gleichzeitig warnt er vor überschätzten Einsparungen bei unruhigen Daten, damit die Pyramide niemals leichtfertig Rechenzeit an aussichtslose Kandidaten verschwendet.
- **Unten vorne (Mitte) — Knoten 2: `KI_NEU` (Der Ausgleichende / Der Misch- & Grenzfall-Spezialist):**
  `KI_NEU` sitzt an der vorderen Basisecke zwischen `KI_NEG` und `KI_POS`. Er bildet das **neutrale Gleichgewicht für komplexe Mischdaten**: Echte Dateien auf einer Festplatte sind selten rein nur Text oder rein nur Zahlen – oft wechseln sich Header, Tabellen, Binärblöcke und komprimierte Abschnitte ab. `KI_NEU` vermittelt genau zwischen `KI_NEG` und `KI_POS` und behält bei Übergängen und Grenzbereichen einen kühlen Kopf.
- **Unten rechts — Knoten 3: `KI_POS` (Der Optimistische / Der Symbol- & Muster-Spezialist):**
  `KI_POS` sitzt an der rechten Basisecke der Pyramide. Er ist der **chancenorientierte Entdecker für diskrete Strukturen und Wiederholungen**: Sobald ein Block wiederkehrende Wörter, XML-/JSON-Tags (`WSONAR`), Programmcode (`BWTCTX`, `E8E9`), Tabellen oder wiederkehrende Byte-Muster (`PYRLZ`, `RANS`) aufweist, erkennt `KI_POS` das volle Einsparpotenzial und schlägt die stärksten strukturauflösenden Operatoren vor.
- **Oben an der Spitze — Knoten 4: `KI_APEX` (Die Pyramidenspitze / Der Meta-Dirigent):**
  Ganz oben an der Spitze der Pyramide laufen die Einschätzungen aller drei Basis-Experten zusammen. `KI_APEX` gewichtet die drei Stimmen mit seinen ganzzahligen `Q10`-Meta-Gewichten (w_neg + w_neu + w_pos = 1024) zu einer einzigen, unbestechlichen Gesamtbewertung:

  Saved_Apex(a) = ⌊ (w_neu · Saved_NEU(a) + w_pos · Saved_POS(a) − w_neg · max(0, Saved_NEU(a) − Saved_NEG(a))) / 1024 ⌋

  Der dritte Term wirkt dabei wie eine eingebaute Sicherheitsbremse: Wenn der vorsichtige `KI_NEG` deutlich weniger Ersparnis sieht als `KI_NEU`, zieht `KI_APEX` diese Differenz gezielt ab.

![Abbildung 51](images/abb_51.png)

*Abbildung 2.47: Die 3D-Tetraeder-Pyramide (`SBW2 v4`) – Auf der Basisachse stehen unten links `KI_NEG` (Wellen, Krümmung & Risikobremse), unten vorne `KI_NEU` (Misch- & Grenzdaten) und unten rechts `KI_POS` (Symbole, Sprache & Muster), während oben an der Spitze `KI_APEX` alle drei Stimmen über 36 Sensoren zur optimalen Wahl aus 162 Aktionen fusioniert.*

#### 2. Der Blick ins Innere eines Knotens: Warum „Klangschalen-Resonanz“ (`x >> 4`)?

Jeder der drei Basis-Experten (`KI_NEG`, `KI_NEU`, `KI_POS`) ist ein eigenständiges, rein ganzzahliges neuronales Netz mit der Architektur **`36 → 64 → 486`** (`162 Aktionen × 3 Zielwerte`: vorhergesagte Byte-Ersparnis, Packzeit und Entpackzeit):

- **1. Der 36-dimensionale Sinneseindruck (`S00..S35` — Sehen ohne Dateiendung):**
  Bevor die Pyramide rechnet, vermisst das C99-Sensormodul (`dll/shark_math.c`) den Datenblock über **36 reine Ganzzahl-Sensoren (`S00..S35`)** – ganz ohne Dateinamen, Dateiendung oder Container-Header zu kennen:
  - **Sensoren `S00..S23` (Physik & Informationsdichte):** Shannon-Entropie H₀, Nachbar-Differenz-Entropie H₁, Nibble-Entropie-Gap (Unterschied zwischen oberen und unteren 4 Bits), Null-/ASCII-/RLE-Dichte, `0xE8/0xE9`-Sprungdichte sowie die Stationarität zwischen vorderer und hinterer Blockhälfte.
  - **Sensoren `S24..S31` (8 C99-Krümmungs- & Stride-Metriken):** Gemessen direkt in `shark_math_sensors_curv8_measure()` für 1D-, 2D-, 3D- und `FP32`-Muster.
  - **Sensoren `S32..S35` (Pipeline-Tiefe & `Z⁴`-Baton-Gedächtnis):** Zeigen der KI an, auf welchem „Stockwerk“ (`Depth 0..15`) sie sich gerade befindet und was im vorherigen Block geschah.

- **2. Die Klangschalen-Aktivierungsfunktion (`x >> 4` statt „toter Neuronen“):**
  Klassische neuronale Netze verwenden oft eine harte `ReLU`-Schwelle: Alle negativen Werte werden brutal auf `0` abgeschnitten – ein einmal negativ gewordenes Neuron verstummt dann komplett („Dying ReLU“).
  In **enshark** schwingt jedes der 64 versteckten Neuronen stattdessen wie eine angeschlagene **Bronzeklangschale**:

  φ_Bowl(x) = x   (falls x > 0)   |   φ_Bowl(x) = −((−x) >> 4)   (falls x ≤ 0)

  Auf der positiven Seite leitet das Neuron den Impuls ungebremst weiter; auf der negativen Seite schwingt es gedämpft mit exakt `1/16` der Amplitude (`Bit-Shift >> 4`, völlig ohne Kommazahlen!) weiter. So bleibt jedes einzelne der 64 Neuronen lebendig, reagiert feinfühlig auf Gegenimpulse und lässt sich in Sekundenbruchteilen nachjustieren.

![Abbildung 52](images/abb_52.png)

*Abbildung 2.48: Klangschalen-Resonanz (`x >> 4`) vs. Klassische ReLU-Abschneidung – Während herkömmliche Netze negative Impulse hart auf Null abschneiden, lässt **enshark**s Klangschalen-Funktion einen gedämpften 1/16-Nachklang (`-((-x) >> 4)`) in reiner Ganzzahlarithmetik schwingen.*

#### 3. Das `Z⁴`-Staffelholz (`Baton`) & die Baustelle mit 4, 8 oder 16 Stockwerken

Eine Datei besteht selten nur aus einem einzigen Block. Damit unsere KI beim Übergang von Block 1 zu Block 2 ihr Wissen nicht vergisst, reichen sich die Blöcke ein vierwertiges ganzzahliges Staffelholz weiter – den **`Z⁴`-Stream-Baton**:

Baton_t = (H₀, H₁, E_Resonanz, LastOp) ∈ {0..1000}⁴

- Trifft der Strom auf eine ruhige, gleichmäßige Fläche, bleibt die Resonanzenergie E_Resonanz hoch und die KI greift sofort wieder zu tiefen Struktur-Werkzeugen.
- Wechselt die Datei plötzlich in hoch-entropisches Rauschen (z. B. ein eingebettetes JPEG-Bild mitten in einem Dokument), dämpft die Stationaritäts-Prüfung die Energie sofort herunter, sodass die KI ohne Verzögerung auf `COL_00 (RAW_BYPASS)` umschaltet.

**Wie tief darf die KI graben? (Die Baustellen-Regel `4 / 8 / 16`):**
Auf jedem Block arbeitet die KI wie ein erfahrener Bauleiter, der selbst entscheidet, welche „Bagger“ (Sammler `COL_01..COL_06`) anrücken und wie viele Stockwerke tief gegraben wird. Nach jedem gewählten Operator (`OP_01..OP_22`) betrachtet die KI das verwandelte Ergebnis erneut mit ihren 36 Sensoren und entscheidet selbstständig, ob ein weiterer Schritt noch echte Bytes spart – bis entweder die **Lyapunov-Konvergenz** erreicht ist (`< 2 Bytes` Netto-Gewinn) oder das Budget des gewählten Modus erreicht wird:
- **`-m fast` (4 Stockwerke, `D = 0..3`):** Schnelle Werkzeuge, maximal 4 Ebenen tief.
- **`-m balanced` (8 Stockwerke, `D = 0..7`):** Ausgewogene Werkzeugwahl, maximal 8 Ebenen tief.
- **`-m max` & `-m competition` (16 Stockwerke, `D = 0..15`):** Volle Tiefe und volle Kraft bis zum letzten eingesparten Byte!

![Abbildung 53](images/abb_53.png)

*Abbildung 2.49: Das `Z⁴`-Baton-Staffelholz & die Autonomie-Budgets (`4 / 8 / 16` Stockwerke) – Über Blockgrenzen hinweg übergibt der `Z⁴`-Baton den aktuellen Resonanzzustand an den nächsten Chunk, während die KI innerhalb des gewählten Budgets (`fast=4`, `balanced=8`, `max=16`) iterativ bis zur Lyapunov-Konvergenz gräbt.*

### 2.12 Modell-Governance (`models/`), Autonomie-Budgets (`4 / 8 / 16`), `SBW2-IQ` & Wissenschaftlicher Echtheitsnachweis

Um höchste Sicherheits-, Transparenz- und Qualitätsstandards im Produktivbetrieb sicherzustellen, ergänzt **enshark `v2.1.0-beta`** das `SBW2 v4`-Gehirn um vier verbindliche Architektur-Säulen:

- **1. Kanonische Modell-Governance (`models/`) & `-u`-Schutzschalter:**
  - Alle aktiven Gewichtsmatrizen liegen ausschließlich im kanonischen Verzeichnis **`models/shark_brain_<FP16>.bin`** (für die aktuelle `SBW2 v4`-Architektur: `models/shark_brain_ffac90e6a48ad1e2.bin`), abgesichert gegen Symlinks und Pfadausbrüche (*Path Traversal*).
  - Beim Versiegeln eines neuen Trainingslaufs (`forge/shark_ai_train.py`) wird jeder Vorgängerstand automatisch atomar als **`models/shark_brain_<FP16>_<YYYYMMDD_HHMMSS>.snap`** archiviert.
  - Weicht der `SHA-512`-Digest der Datei vom offiziellen Release-Anker (`OFFICIAL_SBW2_BRAIN_SHA512`) ab, blockiert **enshark** den automatischen Start, bis der Anwender das Modell ausdrücklich mit **`-u` (`--use-binary`)** freigibt (im Laufzeit-Header klar als `SBW2 v4 [CUSTOM -u]` gekennzeichnet).
  - Das Entpacken (`-x`) bleibt gemäß Abwärtskompatibilitäts-Invariante zu **100 % unabhängig** von jeder `.bin`-Datei, da alle ausgeführten Operatoren und Sammler selbstbeschreibend im `SP20`-Header jedes Blocks protokolliert sind.

- **2. Zentrale Autonomie-Budgets (`MODE_AUTONOMY_BUDGETS`: `4 / 8 / 16` Stockwerke):**
  - Über eine einzige zentrale Steuertabelle in `commands/shark_config.py` gibt der Anwender der KI lediglich das gewünschte Zeit-vs.-Tiefen-Budget vor, während die KI auf jeder Stufe vollkommen autonom entscheidet:
    - **`-m fast` (4 Stockwerke, `D = 0..3`):** Hohe Latenz-Gewichtung — die KI bevorzugt schnelle Werkzeuge (`PYRLZ`, `VORTEX`, `BWTCTX`) und gräbt maximal 4 Ebenen tief.
    - **`-m balanced` (8 Stockwerke, `D = 0..7`):** Ausgeglichene Gewichtung — Standardprofil für den Alltag mit optimaler Balance zwischen Geschwindigkeit und Kompressionstiefe.
    - **`-m max` & `-m competition` (16 Stockwerke, `D = 0..15`):** Minimale bzw. null Latenz-Gewichtung — die KI nutzt alle 16 Ebenen sowie die schwersten Kontext-Sammler (`LDR22`, `RANS64`) bis zur vollständigen Lyapunov-Konvergenz (`< 2 Bytes` Netto-Gewinn).

- **3. Deterministisches Standardmessverfahren `SBW2-IQ-BENCH-V1` (20 Testvektoren):**
  - Zur objektiven, plattformübergreifenden Bewertung der KI-Intelligenz in reiner Ganzzahlarithmetik (ℤ, `0 Float`) misst `evaluate_sbw2_iq_bench_v1()` einen normierten **SBW2-IQ-Wert im Bereich `[70 .. 170]`** über **20 deterministische Referenz-Vektoren** (8 Gold-Domänen `G01..G08`, 8 Struktur-Holdout-Vektoren `H09..H16` und 4 direkt aus dem `SHA-512`-Digest der Kandidaten-Datei geseedete Anti-Overfitting-Vektoren `A17..A20`) aus vier gewichteten Säulen:

  SBW2-IQ = 70 + ⌊ (40 · OracleEff_pm + 30 · RealSave_pm + 15 · GateAcc_pm + 15 · Vitality_pm) / 1000 ⌋

- **4. Wissenschaftlicher Echtheits- & Ablationsnachweis (Keine Regel-Heuristik):**
  - In einem vierstufigen Falsifikations-Audit wurde nachgewiesen, dass **enshark** echt durch seine gelernten Synapsengewichte gesteuert wird: Bei einer **Null-Gewichts-Ablation (`W₁ = 0, W₂ = 0, B₂ = 0`)** fällt das System deterministisch auf `COL_00 (RAW_BYPASS)` (`0 Byte` Ersparnis) zurück, während die trainierte `SBW2 v4`-Matrix ohne jede Dateiendungs- oder Magic-Byte-Abfrage allein aus den 36 physikalischen Sensoren emergente Mehrstufen-Pipelines (wie `CURV1_4+HOLOSPLIT+AFFINE+GRAY3` oder `HELIX3D+AFFINE+GRAY3`) komponiert.

## KAPITEL 3: DER PRAKTISCHE USER GUIDE – BEDIENUNG UND PRAXISBEISPIELE

**Hinweis zur Datensicherheit im Alltag:**

**enshark (`v2.2.0-beta`)** sichert jeden Vorgang durch einen kryptografischen `SHA-512`-Fingerabdruck (Anchor Hash) und eine atomare Quarantäne-Prüfung ab.

Nachdem wir in Kapitel 2 hinter die Kulissen geschaut und sowohl die geometrischen Grundlagen (`G0` bis `G6`) als auch die aktuellen `v2.2.0-beta`-Bausteine (`23 L1-Operatoren OP_00..OP_22`, `7 C99-Sammler COL_00..COL_06` und die 3D-Tetraeder-Pyramiden-KI `SBW2 v4`) von **enshark** kennengelernt haben, geht es nun in die tägliche Praxis. Die gute Nachricht vorweg: Im Alltag musst du dich weder um das Pascalsche Dreieck noch um Tetraeder-Koordinaten, Bit-Mixer oder Speichen-Teilungen kümmern. Die eingebaute `SBW2 v4`-KI und der MDL-Schiedsrichter übernehmen die gesamte Analyse vollautomatisch – du übergibst einfach deine Datei oder deinen Ordner, und **enshark** wählt für jeden einzelnen Datenblock die optimale Pipeline.

### 3.1 Die vier wichtigsten Grundbefehle und Optionen im Alltag

Für die tägliche Arbeit mit **enshark** genügen vier selbsterklärende Hauptbefehle, die direkt über die native Konsole (`cli/enshark_cli.exe`) oder aus dem Verzeichnis `commands/` über `shark_pack.py` aufgerufen werden können:

- **1. Eine Datei oder einen ganzen Ordner verlustfrei packen (`-c` / `--compress`):**
  `enshark_cli.exe -c messdaten.bin` *(bzw. `python shark_pack.py -c messdaten.bin`)*
  Dabei liest **enshark** die Quelldatei (oder einen kompletten Verzeichnisbaum inklusive leerer Unterordner) ein, berechnet vorab den kryptografischen `SHA-512`-Anchor-Hash, scannt den Strom mit dem Gear-Hash-CDC-Deduplikator und der `SBW2 v4`-Pyramiden-KI, wählt per MDL-Router automatisch die beste Pipeline (`OP_00..OP_22` → `COL_00..COL_06`) und schreibt den fertig gesicherten `.esk`-Container (`ESK!`). Mit `-o ziel.esk` lässt sich bei Bedarf ein eigener Ausgabepfad angeben.

- **2. Ein Archiv wieder bitgenau entpacken und verifizieren (`-x` / `--extract`):**
  `enshark_cli.exe -x messdaten.bin.esk` *(bzw. `python shark_pack.py -x messdaten.bin.esk`)*
  Der Entpacker liest den `.esk`-Dateikopf (oder ein bestehendes Legacy-`.elp8`-Archiv) und die selbstbeschreibenden `SP20`-Chunk-Rahmen aus,

- **3. Ein Archiv mit Argon2id + XChaCha20-Poly1305 verschlüsseln (`-e` / `--encrypt`):**
  `enshark_cli.exe -c vertraulich.csv -e` *(bzw. `python shark_pack.py -c vertraulich.csv -e`)*
  Komprimiert zuerst die Daten („Compress-then-Encrypt“) und verschlüsselt den Datenstrom anschließend nach BSI-Passwortrichtlinie (mindestens 12 Zeichen, Groß-/Kleinbuchstaben, Ziffer und Sonderzeichen) mit `Argon2id` und `XChaCha20-Poly1305`.

![Abbildung 49](images/abb_49.png)

*Abbildung 3.1: Post-Quantum-Sicherer Vault & Kryptografische Integrität – Mehrstufige Sicherheitsarchitektur aus speicherharter `Argon2id`-Schlüsselableitung, `XChaCha20-Poly1305`-`AEAD`-Verschlüsselung, optionalem Bit-3 `HMAC-SHA512`-Ursprungssiegel und konstantzeitiger `SHA-512`- (`SHA-256`-Alternativ-) Integritätsprüfung.*

- **4. Den eingebauten Mehrstufen-Selbsttest starten (`--self-test`):**
  `enshark_cli.exe --self-test --debug` *(bzw. `python shark_pack.py --self-test --debug`)*
  Prüft in wenigen Sekunden die nativen C99-Kerne (`shark_math.dll`, `shark_worker.dll`, `shark_vault.dll` & `SBW2 v4`), die `SHA-512`-Container-Integrität, die `XChaCha20-Poly1305`-Verschlüsselung, leere 0-Byte-Dateien sowie das Packen und Entpacken kompletter Verzeichnisbäume (`ENSH`).

**Wichtige Zusatzschalter für Feinsteuerung & Sicherheit:**

- **`-m fast` / `-m balanced` / `-m max` / `-m competition`:** Wählt das Arbeitsprofil – `fast` setzt auf maximale Geschwindigkeit (4 Stockwerke, `D = 0..3`), `balanced` (Standard) nutzt alle 23 Operatoren und 7 Sammler ausgewogen (8 Stockwerke, `D = 0..7`, bis `Scale 16x`), `max` schaltet volle Tabellentiefe (16 Stockwerke, `D = 0..15`, `Scale 64x` + `LDR22`) frei, und `competition` aktiviert deterministischen Hochverdichtungsbetrieb (`64-MiB`-Blöcke + `128-MiB`-Cross-Chunk-Kontext).
- **`--key-file <schlüsseldatei>`:** Versieht das Archiv mit einem zusätzlichen 64-Byte-Echtheits-Siegel (`HMAC-SHA512`, Bit-3 Origin Authentication Tag).
- **`-f` (`--force`):** Erlaubt ausdrücklich das Überschreiben bereits vorhandener Zieldateien oder Zielordner.
- **`--single-core` & `--use-vram`:** Begrenzt die Verarbeitung auf 1 CPU-Kern (`--single-core`) bzw. schaltet optional das GPU-VRAM-Backend `G9_VRAM_CARAVAN` (`--use-vram`) frei.
- **`-bi` (`--brain-info`):** Zeigt das geladene `SBW2 v4`-KI-Gehirn (`models/shark_brain_ffac90e6a48ad1e2.bin`), dessen versiegeltes `PRV1`-Gegenbeweis-Zertifikat sowie den `SHA-512`-Fingerprint an.
- **`-u` (`--use-binary`):** Autorisiert ausdrücklich eine selbst trainierte `models/shark_brain_<FP16>.bin`, deren `SHA-512`-Hash vom offiziellen Release-Fingerprint (`OFFICIAL_SBW2_BRAIN_SHA512`) abweicht.
- **`-p` (`--protocol`):** Gibt im Abschlussbericht statt des kompakten `Champion Core`-Einzeilers die vollständige Multi-Pipeline-Tabelle (`Winning Cores`) aller eingesetzten Kerne aus.
- **`-s` (`--shorts [SUCHBEGRIFF]`):** Öffnet direkt im Terminal das interaktive 5-Seiten-Abkürzungs- & Fachglossar (`-s` zum Blättern/Suchen per `/`, oder z. B. `-s GRAY3` für eine Direktsuche).
- **`-ed` (`--extra-debug`):** Aktiviert den Entwickler-Audit-Modus mit detaillierten Controlling- und Speicher-Logs.

### 3.2 Praxisbeispiele: Welcher Datentyp profitiert wie?

Je nach Herkunft deiner Daten schaltet **enshark** automatisch in unterschiedliche Operatoren und Sammler. Vier typische Beispiele aus dem Alltag zeigen, wie das Zusammenspiel in der Praxis wirkt:

- **Praxisbeispiel 1: Industrie-Steuerungen (SPS) und Sensor-Messreihen:**
  - **Ausgangslage:** Eine Maschinensteuerung (etwa eine Siemens SIMATIC S7) protokolliert Temperatur-, Druck- oder Positionswerte als 64-Bit-Gleitkommazahlen (`LREAL` nach `IEEE 754`) im 8-Byte-Takt.
  - **So arbeitet enshark:** Die `SBW2 v4`-KI erkennt sofort den strengen 8-Byte-Herzschlag und schaltet auf 8-Byte-Spur-Operatoren (`CURV1_8`, `PHASE4`) und Wellen-Sammler (`COL_05_VORTEX_WAVE` / `G6`). Während vordere Bytes mit unveränderter Größenordnung gebündelt werden, fängt die Differenzbildung sanfte Messwellen ab. Das Archiv schrumpft deutlich – und bleibt dank `SHA-512`-Anker revisionssicher.

- **Praxisbeispiel 2: KI-Modelle, Tensor-Gewichte und 3D-Simulationsdaten:**
  - **Ausgangslage:** Große Gewichtstabellen neuronaler Netze (`.safetensors`, `FP32`/`FP16`) oder räumliche Gitterdaten (Voxel) weisen viele kleine Zahlenwerte und räumliche Nachbarschaften auf.
  - **So arbeitet enshark:** Je nach Struktur greifen `HELIX3D`, `TETRA3D`, `FP32` und `BITPLANE` (Bit-Ebenen-Röntgenblick mit Pascalschem Dreieck) in Kombination mit `COL_05_VORTEX_WAVE` oder `COL_01_TEXT_RANS_CTX`. Ruhige obere Bit-Folien und Exponenten-Spuren werden hochverdichtet, ohne dass auch nur eine Nachkommastelle verloren geht.

- **Praxisbeispiel 3: Datenbank-Exporte, Tabellen und Quellcode:**
  - **Ausgangslage:** Strukturierte Textdateien, Logbücher oder Tabellen wiederholen dieselben Schlüsselwörter und Zahlenmuster in kurzen Abständen.
  - **So arbeitet enshark:** Hier spielen `MTF256`, `TETRA3D` und der Wort-/Tabellen-Resonator (`COL_03_WORD_SONAR` inkl. `SHARK_SONAR`) ihre Stärken aus und verwandeln häufig genutzte Zeichenfolgen und vertikale Zahlenreihen in hochkomprimierbare Symbol- und Nullen-Ketten.

- **Praxisbeispiel 4: Bereits komprimierte Medien (`ZIP`, `MP4`, `JPG`) oder verschlüsselte Tresore:**
  - **Ausgangslage:** Du packst einen Ordner, in dem neben Messdaten auch bereits hochkomprimierte Videos oder verschlüsselte Dateien liegen.
  - **So arbeitet enshark:** Beim 16-KiB-Rauschtest erkennt der Router sofort, dass sich die verschlüsselten Blöcke nicht weiter verdichten lassen. Er schaltet für genau diese Blöcke blitzschnell in den Direktdurchlauf (`COL_00_RAW_BYPASS` / Gang `G0`), speichert sie `1:1` ohne Zeitverlust durch und versieht sie dennoch mit dem vollen kryptografischen Anchor-Hash des `.esk`-Containers.

### 3.3 Eingebaute Sicherheits-Schutzschilde im täglichen Betrieb

Damit im Alltag weder durch Bedienungsfehler noch durch beschädigte Dateien aus dem Internet ein Schaden entsteht, folgt **enshark** den strengen Sicherheitsregeln der `.esk`-Spezifikation:

- **Atomare Quarantäne beim Entpacken:** **enshark** schreibt entpackte Daten zunächst immer in eine geschützte, unsichtbare Zwischendatei. Erst wenn alle Blöcke vollständig wiederhergestellt sind und der kryptografische Anchor-Hash zu 100 Prozent übereinstimmt, wird die Datei am Zielort freigegeben. Bei einem Übertragungsfehler erhältst du niemals eine heimlich beschädigte Datei.
- **Schutz vor versehentlichem Überschreiben:** **enshark** lehnt es automatisch ab, die Quelldatei direkt zu überschreiben, und überschreibt bestehende Zieldateien nur dann, wenn du dies ausdrücklich mit `-f` (`--force`) freigibst.
- **Schutz vor „Dekompressions-Bomben“:** Weil im `.esk`-Kopfbereich sowohl die exakte Originalgröße als auch die zulässige Blockgröße fest verankert sind, bricht der Entpacker sofort ab, falls ein manipuliertes Archiv versucht, den Arbeitsspeicher unkontrolliert zu fluten.


## KAPITEL 4: EINORDNUNG, STÄRKENPROFIL & PHYSIKALISCHE GRENZEN

Nach dem Blick in die praktische Bedienung stellt sich für jeden Anwender und Fachleser die Frage: Wo liegt der besondere Mehrwert von **enshark (`v2.2.0-beta`)** gegenüber herkömmlichen Ein-Algorithmus-Packprogrammen – und wo verlaufen die unverrückbaren Grenzen der Datenkompression?


### 4.1 Einordnung gegenüber klassischen Wörterbuch-Packprogrammen

Klassische Allzweck-Packer arbeiten überwiegend nach einem einzigen festen Prinzip (meist einer gleitenden Wörterbuchsuche): Sie suchen im Datenstrom nach wiederkehrenden Zeichenketten und ersetzen Wiederholungen durch einen kurzen Verweis auf eine frühere Stelle.

Bei strukturierten Zahlenräumen, 64-Bit-Sensorprotokollen, mehrdimensionalen Matrizen oder KI-Gewichten stößt eine reine Text-Wörterbuchsuche jedoch oft an Grenzen, weil identische Zahlen selten exakt als lange Byte-Kette wiederkehren, sondern sich sanft verändern oder in festen Taktabständen (z. B. alle 8 Bytes) liegen. Genau hier ergänzt **enshark** die klassische Welt:

- **Struktur-Vorordnung & KI-Routing vor der Entropie-Codierung:** **enshark** ersetzt die bewährte Entropie-Codierung nicht, sondern schaltet ihr mit dem deterministischen `SBW2 v4`-KI-Gehirn, den 23 bijektiven 32-KiB-Operatoren (`OP_00..OP_22`) und den 7 nativen C99-Sammlern (`COL_00..COL_06`) eine geometrische, kombinatorische, neuronale und ring-arithmetische Vorstufe vor, die verborgene Ordnungen überhaupt erst sichtbar macht.
- **Aktiver Integritäts-Anker statt passiver Prüfsumme:** Während klassische Formate eine Prüfsumme lediglich ans Dateiende anhängen, koppelt das `.esk`-Format den kryptografischen Fingerabdruck (`SHA-256` / `SHA-512`) direkt an die Rad-Geometrie und erzwingt beim Entpacken eine atomare Quarantäne-Prüfung.
- **Bewusste Spezialisierung statt Einheitslösung:** Auf reinen Fließtexten arbeiten hochoptimierte Wörterbuch-Packer oft bereits nahe am Optimum; seine besondere Stärke spielt **enshark** überall dort aus, wo Zahlenfolgen, 8-Byte-Takte, dünn besetzte Bit-Ebenen oder dreidimensionale Nachbarschaften dominieren.

### 4.2 Physikalische und mathematische Grenzen (Das Shannon-Limit)

In der Geschichte der Informatik tauchten immer wieder Versprechen auf, man könne jede beliebige Datei beliebig oft hintereinander komprimieren. Die Mathematik zeigt jedoch mit unbestechlicher Klarheit, dass dies unmöglich ist – und **enshark** respektiert diese Grenzen ohne Einschränkung:

- **Das Schubfachprinzip (*Pigeonhole Principle*):**
  Wenn man 100 Tauben auf 99 Taubenschläge verteilt, müssen mindestens zwei Tauben im selben Schlag sitzen. Übertragen auf die Informatik bedeutet das: Kein verlustfreier Algorithmus der Welt kann *alle* möglichen Dateien verkleinern, ohne dass zwei verschiedene Originaldateien dasselbe Archiv ergäben – was ein eindeutiges Entpacken unmöglich machen würde. Wird eine Datei kleiner, muss eine andere zwangsläufig gleich groß bleiben oder minimal wachsen.

- **Die Shannon-Entropie (Der wahre Informationsgehalt):**
  Der Begründer der Informationstheorie, Claude Shannon, bewies 1948, dass jede Datenquelle eine feste Untergrenze für die verlustfreie Komprimierung besitzt: die sogenannte Entropie. Besteht eine Datei bereits aus echtem Zufallsrauschen oder ist sie sauber verschlüsselt (wie ein AES-Tresor oder ein fertiges MP4-Video), enthält jedes Byte die maximal möglichen `8 Bit` an unvorhersehbarer Information. Eine weitere Verkleinerung ist dann physikalisch und mathematisch ausgeschlossen.

- **ensharks ehrliche Antwort darauf (Raw Bypass / Gang G0):**
  Anstatt gegen diese Naturgesetze anzukämpfen und Zufallsdaten durch nutzlose Rechenarbeit aufzublähen, erkennt **enshark** unkomprimierbare Blöcke bereits im 16-KiB-Rauschtest und reicht sie über `COL_00_RAW_BYPASS` (Gang `G0`) unverändert `1:1` durch. So bleibt das Archiv im schlechtesten Fall praktisch genauso groß wie das Original – profitiert aber dennoch vom vollen kryptografischen Schutz des `.esk`-Containers.

---

## ANHANG: GLOSSAR & VERZEICHNIS DER TECHNISCHEN NORMEN

- **AEAD (Authenticated Encryption with Associated Data):**
  Authentifizierte Verschlüsselung (`Argon2id` + `XChaCha20-Poly1305` `secretstream`, Schalter `-e`), die sowohl die Vertraulichkeit der komprimierten Nutzdaten als auch den Schutz vor unbemerkter Manipulation an Header- und Block-Metadaten garantiert.

- **Anchor-Hash (Sicherheits-Anker):**
  Ein kryptografischer Fingerabdruck (`SHA-256` oder `SHA-512`), den **enshark** noch vor dem Packen über die gesamte Originaldatei berechnet und im Kopf des `.esk`-Archivs ablegt. Er dient doppelt: Zum einen legt er die Startspeiche (`S₀`) des Wheel-8-Spiralrads fest, zum anderen prüft der Entpacker damit bis auf das letzte Bit die Unversehrtheit der wiederhergestellten Datei.

- **ARM / x86 (CPU-Architekturen):**
  Die beiden wichtigsten Bauarten moderner Computerprozessoren (x86 steckt in den meisten Windows-PCs und Laptops, ARM in Smartphones, Tablets und modernen Mac-Computern). Weil **enshark** streng ohne Fließkommazahlen arbeitet, liefert das Programm auf beiden Prozessorwelten bitgenau identische Ergebnisse.

- **ASCII (American Standard Code for Information Interchange):**
  Ein klassischer Zeichensatz-Standard, der Buchstaben, Ziffern und Steuerzeichen festen Zahlenwerten zuordnet. Im `.esk`-Archiv sorgen die vier ASCII-Zeichen `„ESK!“` ganz am Dateianfang als Erkennungszeichen („Magic Bytes“) dafür, dass das Archivformat sofort erkannt wird.

- **Atomare Quarantäne:**
  Ein Sicherheitsmechanismus beim Entpacken: **enshark** schreibt wiederhergestellte Daten zunächst in eine unsichtbare, abgeschirmte Zwischendatei. Erst wenn alle Blöcke vollständig entpackt sind und der Prüf-Hash exakt mit dem gespeicherten Anchor-Hash übereinstimmt, wird die Datei in einem einzigen Schritt am Zielort freigegeben.

- **B0_SHARK_DATA_MARKER (Kausaler Daten-Marker-Scout):**
  Die erste Vorstufe der frühen **enshark**-Scout-Pipeline (`dll/shark_data_marker.c`): Durchläuft den Eingabestrom in einem einzigen linearen Pass und zerlegt ihn bijektiv in kompakte 4-Byte-Spannen `[uint24_le len, uint8 action_id]` (∑ L_j = N) mit mathematisch geprüftem Netto-Bytegewinn.

- **B2_HOLO_PYRRHA (4-Vertex-Pyramiden-Makro-Scout):**
  Verschiebungsinvarianter Makro-Deduplizierer (`dll/shark_holo_pyrrha.c`, Stream-Magic `PYR3`), der über mehrgigabytegroße Datenströme hinweg wiederkehrende Makroblöcke im konstanten `O(1)`-RAM erkennt und auf eine komprimierte 3-Spalten-Referenzmatrix abbildet.

- **Big-Endian (Network Byte Order):**
  Eine festgelegte Speicherreihenfolge für mehrstellige Zahlen im Computer, bei der das höchstwertige Byte (der „grobe Zahlenkopf“) immer ganz vorne an erster Stelle steht. Alle Zahlenfelder im `.esk`-Dateikopf folgen dieser einheitlichen Norm.

- **Bijektion / Bijektive Abbildung:**
  Ein mathematischer Begriff für eine streng umkehrbare Eins-zu-eins-Zuordnung (wie ein perfektes Puzzle). Jedem Element der Originaldatei entspricht genau ein Element im verarbeiteten Block – und umgekehrt. Dadurch ist mathematisch garantiert, dass beim Packen und Entpacken niemals Information verloren geht.

- **Bit & Byte:**
  Das Bit (kurz für „Binary Digit“) ist die kleinste digitale Informationseinheit und kennt nur zwei Zustände: `0` (AUS) oder `1` (AN). Acht Bits zusammen ergeben ein Byte, das genau `256` verschiedene Zustände (die Zahlen von `0` bis `255`) darstellen kann.

- **CDC-Deduplikator (`dll/shark_deduplicate.c`):**
  Phasenfreier 32-Byte-Gear-Hash-Anker-Scanner (*Content-Defined Chunking*) mit 8-fach-Hash-Tabelle und bidirektionaler 64-Bit-Wort-Expansion, der wiederkehrende Datenblöcke bereits beim Einlesen erkennt.

- **Chunk (Datenblock):**
  Ein handlicher Teilabschnitt einer großen Datei. **enshark** zerlegt Eingabedateien standardmäßig in 1-MiB- bis 16-MiB-Chunks, damit der MDL-Router für jeden Abschnitt einzeln die beste Kompressions-Pipeline auswählen kann.

- **CLI (Command Line Interface):**
  Die Kommandozeile (Eingabeaufforderung oder Terminal), über die Programme wie **enshark** schnell, direkt und ohne grafische Umwege per Textbefehl gesteuert oder in automatische Abläufe (Skripte) eingebunden werden können.

- **CPU (Central Processing Unit):**
  Der Hauptprozessor eines Computers, der alle Rechenbefehle ausführt.

- **Dekompressions-Bombe (Decompression Bomb):**
  Ein manipuliertes, winziges Archiv, das beim Entpacken absichtlich gigantische Datenmengen erzeugt, um den Arbeitsspeicher eines Computers zum Absturz zu bringen. **enshark** verhindert dies, indem die exakte Originalgröße und maximale Blockgröße im `.esk`-Kopf fest begrenzt sind.

- **Ed25519 / HMAC-SHA512 (Echtheits-Siegel):**
  Moderne kryptografische Signatur- und Prüfverfahren. Im `.esk`-Format können sie optional als `64 Byte` langes „Origin Authentication Tag“ im Datei-Kopf eingebettet werden, um nicht nur die Unversehrtheit der Daten, sondern auch die Identität des Absenders abzusichern.

- **.esk (Enshark Stream Container):**
  Das offene, codec-agnostische binäre Container- und Transportformat von **enshark** (`Magic Bytes: 0x45 0x53 0x4B 0x21` / `„ESK!“`, Version `0x01`) für durchsuchbare Archive, unbegrenztes Socket-Streaming (`Flag 0x20`), bidirektionalen Pre-Transfer-Self-Test (`Codec ID 0xFE`), TLV-Erweiterungen, `HMAC-SHA512`-Authentifizierung (`Flag 0x08`) und `Argon2id` + `XChaCha20-Poly1305`-AEAD-Verschlüsselung (`Flag 0x10`), spezifiziert im IETF Internet-Draft **`draft-enshark-esk-00`** (inklusive abwärtskompatibler Entpack-Unterstützung für bestehende `.elp8`-Archive).

- **ENSH (enshark Directory Bundler):**
  Das verlustfreie 16-Byte-ausgerichtete Verzeichnis-Bündelungsformat von **enshark** (`commands/shark_ensh_stream.py`), das ganze Ordnerbäume inklusive leerer Unterverzeichnisse durch `SHA-512`-Duplikaterkennung (`ENTRY_REF`), Sub-Datei-Erkennung (`ENTRY_SLICE`) sowie 2.-Ordnung-Audio-Glättung (`ENTRY_WAV_D2`) vorverdichtet.
- **Flags (Status-Schalter):**
  Einzelne Bits innerhalb eines Steuer-Bytes im Datei-Kopf, die wie kleine Kippschalter bestimmte Funktionen ein- oder ausschalten (z. B. ob das gegenläufige Spiralrad oder eine digitale Echtheits-Signatur aktiv ist).

- **FWHT (Fast Walsh-Hadamard Transform):**
  Eine schnelle, rein ganzzahlige orthogonale Transformation (ohne Kommazahlen oder Trigonometrie), die in Gang `G11` (`G11_CALM_WORD_AI`) auf 64 Dimensionen arbeitet, um komplexe Bit-Abhängigkeiten vor der Wahrscheinlichkeits-Verfeinerung zu entkoppeln.

- **G13_SHARK_TENSOR_AI (64-KiB-Holospace-Tensor-Kompressor):**
  Der dreizehnte Kompressionsgang (`dll/shark_tensor_ai.c`, Formatkennung `GH13`), der strukturierte Daten und KI-Modellgewichte (`.safetensors`, `FP32`, `FP16`) in geschlossene 64-KiB-Zonen aufteilt, entlang des dominanten Spurabstands in Exponenten- und Mantissen-Ebenen zerlegt und jede Ebene nach dem MDL-Prinzip rein ganzzahlig codiert (`0 Float`, `0 VRAM`).

- **GB (Gigabyte):**
  Speichereinheit für große Datenmengen: `1 Gigabyte` entspricht im dezimalen Maßsystem `1.000 Megabyte` (`1 Milliarde Bytes`).

- **Geodäte (Kürzeste Ring-Distanz):**
  Der kürzeste Weg zwischen zwei Punkten auf einer gekrümmten Fläche oder einem Kreis. Auf der 256-Stunden-Uhr von **enshark** wählt der Algorithmus zwischen zwei Byte-Werten immer den kürzeren Schritt vorwärts oder rückwärts (maximal `−128` bis `+127`), um künstliche Sprünge am Überlaufpunkt (`255 ↔ 0`) zu vermeiden.

- **Header (Datei- bzw. Block-Kopf):**
  Der streng genormte Vorspann am Anfang einer Datei oder eines Datenblocks. Er enthält keine Nutzdaten, sondern den „Steckbrief“ für den Entpacker (z. B. Dateityp, Originalgröße, gewählte Pipeline und Prüfsumme).

- **IANA (Internet Assigned Numbers Authority):**
  Die internationale Koordinierungsstelle, die weltweit eindeutige technische Kennungen im Internet verwaltet – darunter auch der im Entwurf `draft-enshark-esk-00` beantragte Hersteller-Medientyp **`application/vnd.esk`**.

- **IEEE 754 (Standard for Floating-Point Arithmetic):**
  Internationale Industrienorm des *Institute of Electrical and Electronics Engineers* (erstveröffentlicht 1985, aktuell `IEEE 754-2019`). Sie legt fest, wie Prozessoren Gleitkommazahlen (Kommazahlen) binär darstellen und runden. **enshark** schließt IEEE-754-Operationen im gesamten Rechenwerk strikt aus, um Rundungsfehler und Hardware-Abweichungen zwischen verschiedenen CPU-Architekturen (z. B. x86 und ARM) mathematisch unmöglich zu machen.

- **IETF / RFC Internet-Draft:**
  Die *Internet Engineering Task Force* (`IETF`) ist das internationale Gremium zur Entwicklung offener Internet- und Protokollstandards (veröffentlicht als „Request for Comments“, kurz `RFC`). **`draft-enshark-esk-00`** ist der offizielle technische Standard-Entwurf für das `.esk`-Containerformat (und ersetzt `draft-heilos-eulno-elp8-00`).

- **KB vs. KiB (Kilobyte vs. Kibibyte):**
  In der Computerwelt gibt es zwei Zählweisen: `1 Kilobyte (KB)` steht im dezimalen System für glatte `1.000 Bytes`. Weil Computer jedoch in Zweierpotenzen rechnen, steht `1 Kibibyte (KiB)` exakt für `2¹⁰ = 1.024 Bytes` (`16 KiB` sind also `16.384 Bytes`, `32 KiB` sind `32.768 Bytes`).

- **Kombinadik (Combinadics):**
  Ein mathematisches Nummerierungsverfahren aus der Kombinatorik. Mithilfe des Pascalschen Dreiecks ordnet es jeder möglichen Stellung von `k` Einsen in einer Bit-Zeile eine eindeutige Platznummer (Rang) zu – und rechnet sie beim Entpacken ebenso eindeutig wieder zurück.

- **Latent Space (Latentraum) & Tensor:**
  Begriffe aus der künstlichen Intelligenz: Ein Tensor ist ein mehrdimensionales Zahlengitter (die Erweiterung einer Tabelle in drei oder mehr Dimensionen). Als *Latent Space* bezeichnet man den inneren mathematischen Raum eines KI-Modells, in dem verwandte Merkmale räumlich nah beieinander liegen.

- **LFU (Least Frequently Used / VIP-Cache):**
  Eine Speicherstrategie, bei der selten abgerufene Einträge zugunsten besonders häufig genutzter „Stammgäste“ verdrängt werden. An der Spitze der Triple-Pyramide in Gang `G12` hält ein 512-Slot-VIP-LFU-Cache die wichtigsten Muster sofort griffbereit.

- **LTM (Long-Term Memory / Langzeitgedächtnis):**
  Ein großvolumiger Assoziativspeicher, der auch weit zurückliegende Muster im Datenstrom wiederfindet. In Gang `G12` bildet ein auf 16-Byte-Grenzen ausgerichtetes 21-Bit-LTM (`2.097.152` Einträge) das breite Fundament der Triple-Pyramide.

- **LREAL (64-Bit-Gleitkommazahl in der Industrie-Automatisierung):**
  Datentyp in Speicherprogrammierbaren Steuerungen (`SPS`, z. B. Siemens SIMATIC S7), der hochgenaue Sensor- und Messwerte nach der Norm `IEEE 754` in exakt `8 Bytes` (`64 Bits`) hintereinander im Speicher ablegt.

- **Magic Bytes (Erkennungs-Bytes):**
  Eine festgelegte Folge von Bytes ganz am Anfang einer Datei oder eines Netzwerk-Streams (bei **enshark** die 4-Byte-ASCII-Signatur `„ESK!“` = `0x45 0x53 0x4B 0x21` gefolgt vom Versionsbyte `0x01`), an der Betriebssysteme und Netzwerk-Parser das `.esk`-Format zweifelsfrei erkennen – unabhängig von der Dateiendung.

- **MB vs. MiB (Megabyte vs. Mebibyte):**
  Analog zu `KB` und `KiB` steht `1 Megabyte (MB)` für `1.000.000 Bytes`, während `1 Mebibyte (MiB)` exakt `2²⁰ = 1.048.576 Bytes` (`1.024 Kibibyte`) umfasst.

- **MDL (Minimum Description Length / Minimale Beschreibungslänge):**
  Ein Grundprinzip der Informationstheorie: Von mehreren möglichen Beschreibungen derselben Daten ist diejenige am besten, die insgesamt am wenigsten Speicherplatz benötigt. In **enshark** wählt der MDL-Router nach diesem Prinzip für jeden Block die Pipeline mit der kleinsten Byte-Anzahl.

- **Modulo (Restklassen-Rechnung, z. B. `mod 256` oder `mod 8`):**
  Das Rechnen auf einem geschlossenen Zifferblatt (wie bei einer Uhr). Bei `mod 256` springt die Zahl nach `255` wieder auf `0` zurück; bei `mod 8` (dem Wheel-8-Spiralrad) wiederholen sich die Speichen-Nummern `0` bis `7` immer wieder im Kreis.

- **MTF (Move-To-Front / Nach vorne holen):**
  Ein Verfahren, das wie ein Bücherstapel funktioniert: Jedes gelesene Zeichen wird sofort nach ganz oben auf Platz 0 gelegt. Wiederholen sich bestimmte Zeichen häufig, entsteht eine lange Folge aus Nullen und kleinen Platznummern.

- **Nibble (Halb-Byte):**
  Eine Gruppe aus `4 Bits` – also genau ein halbes Byte. Ein Nibble kann `16` verschiedene Werte annehmen (`0` bis `15` bzw. hexadezimal `0` bis `F`). Jedes Byte besteht aus einem oberen (*High-Nibble*) und einem unteren Halb-Byte (*Low-Nibble*).

- **Pascalsches Dreieck:**
  Ein klassisches Zahlendreieck aus der Kombinatorik (benannt nach Blaise Pascal), bei dem jede Zahl die Summe der beiden Zahlen direkt schräg darüber ist. **enshark** nutzt es in Gang `G4` (und `BITPLANE`) als `17 Kilobyte` kleine Nachschlagetabelle, um 64-Bit-Zeilen verlustfrei in kompakte Platznummern umzurechnen.

- **PE-BCJ (Portable Executable Branch/Call/Jump-Normalizer):**
  Bijektiver Vorfilter (`dll/shark_pe_normalizer.c`, Operator `E8E9`), der relative x86/x86-64-Sprung- und Aufrufadressen (`0xE8` / `0xE9`) in `.exe`- und `.dll`-Dateien geschlossen im Restklassenring ℤ/2³²ℤ auf absolute Zieladressen normalisiert.

- **Pre-Inflate (`EZIP` — RFC-1951-Container-Filter):**
  Kopfzeilenfreier C99-Vorfilter (`dll/shark_preinflate.c`), der eingebettete `Deflate`-Streams innerhalb von `ZIP`-, `DOCX`-, `XLSX`-, `PPTX`-, `JAR`- und `APK`-Dateien bitgenau entfaltet und beim Entpacken wieder `SHA-512`-identisch rekonstruiert.

- **rANS (Range Asymmetric Numeral Systems):**
  Ein modernes, patentfreies Entropie-Kodierverfahren, das ganze Symbol-Wahrscheinlichkeiten (256-stufig oder binär) in einem einzigen ganzzahligen Zustandswert verdichtet und nahezu das theoretische Shannon-Limit erreicht. **enshark** nutzt deterministisches C99-rANS in allen Entropie-Sammlern (`COL_01..COL_06`).

- **Raw-Bypass (Direktdurchlauf, `COL_00_RAW_BYPASS` / Gang G0):**
  Das unveränderte `1:1`-Durchreichen eines Datenblocks ohne Kompressionsversuch. Wird aktiviert, wenn Daten aus reinem Zufallsrauschen bestehen oder bereits optimal gepackt sind, um eine künstliche Vergrößerung der Datei zu verhindern.

- **SBW1 (Shark Brain Weights v1):**
  Das mit einem 128-Byte-`SHA-512`-Header versiegelte binäre Gewichtsformat (`shark_brain.bin`) des frühen deterministischen KI-Gehirns (`commands/shark_ai_brain.py`), das über ein ganzzahlig quantisiertes `Q16`-MLP (`28 → 32 ReLU → 90`) einen `O(1)`-RAM-Ausführungsplan (`MasterPlan`) kompilierte (spezifiziert in `docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md` und `ENSHARK_SPEC_AI_BRAIN_DE.md`).

- **SBW2 & PRV1 (`Shark Brain Weights v2` · 3D Tetrahedron Pyramid):**
  Aktuelles KI-Gewichtsformat in **enshark `v2.1.1-beta`** (`models/shark_brain_ffac90e6a48ad1e2.bin`): Quantisiertes `Q16`-Ganzzahl-Netzwerk (`36 → 64 → 486` über 162 Aktionen) aus 3 spezialisierten Experten (`KI_NEG`, `KI_NEU`, `KI_POS` + `KI_APEX`), versiegelt durch das `PRV1`-Gegenbeweis-Manifest und eine 64-Byte-`SHA-512`-Signatur (`enshark_cli.exe -bi`).

- **SBW2-IQ-BENCH-V1 (Deterministischer Ganzzahl-Intelligenz-Benchmark):**
  Normiertes Bewertungsverfahren (ℤ, `0 Float`, Skala `[70 .. 170]`) über 20 Referenz-Vektoren (8 Gold-Domänen, 8 Struktur-Holdouts und 4 aus dem `SHA-512`-Digest geseedete Anti-Overfitting-Vektoren), das Oracle-Effizienz, reale C99-Byte-Ersparnis, Bypass-Treffsicherheit und Klangschalen-Vitalität misst.

- **SHA-256 & SHA-512 (Secure Hash Algorithm):**
  Weltweit anerkannte kryptografische Prüfverfahren, die aus einer beliebig großen Datei einen eindeutigen digitalen Fingerabdruck fester Länge (`256 Bits = 32 Bytes` bzw. `512 Bits = 64 Bytes`) berechnen. Schon die Änderung eines einzigen Bits in der Datei verändert den Fingerabdruck komplett.

- **Shannon-Entropie:**
  Ein nach dem Mathematiker Claude Shannon benanntes Maß für den Informationsgehalt und die Unordnung (Zufälligkeit) einer Datenfolge. Je höher die Entropie (maximal `8 Bit` pro Byte bei reinem Rauschen), desto weniger lässt sich eine Datei verlustfrei verkleinern.

- **SP20 (`Stream Pipeline v2.0 Frame`):**
  Selbsterklärender Chunk-Rahmen (`b"SP20" + n_ops + col_id + ops`) in **enshark `v2.1.1-beta`**, der mehrstufige bijektive Operator-Ketten (`OP_00..OP_22`, Tiefe `1..8`) mit jedem der 7 nativen C99-Entropie-Sammler (`COL_00..COL_06`) verbindet.

- **Split-Probe (32-KiB-Testfahrt):**
  Ein Schnelltest-Verfahren von **enshark**, bei dem `16 KiB` vom Anfang und `16 KiB` aus der Mitte eines Datenblocks kombiniert werden, um Spezial-Transformationen realistisch zu testen, ohne von stiller Einleitung (z. B. bei Musikdateien) getäuscht zu werden.

- **Stride (Sprungweite):**
  Der feste Abstand in Bytes, mit dem **enshark** durch den linearen Arbeitsspeicher springt (z. B. `s = 1` für den direkten Nachbarn, `s = 32` für eine Tabellenzeile oder `s = 512` für eine ganze 3D-Schicht).

- **Tetraeder (3-Simplex):**
  Eine Pyramide mit dreieckiger Grundfläche und insgesamt vier Eckpunkten. Es ist das geometrisch kleinste echte dreidimensionale Raumgebilde. **enshark** zerlegt in Gang `G3` (`TETRA3D`) kleine `2×2×2`-Datenwürfel in zwei solche Vierer-Pyramiden.

- **Voxel (Volume Pixel):**
  Ein dreidimensionaler Datenpunkt in einem Raumgitter – das räumliche Gegenstück zu einem zweidimensionalen Bildpunkt (Pixel).

- **XOR (Exklusiv-ODER, Symbol ⊕):**
  Eine grundlegende logische Bit-Operation: Vergleicht man zwei Bits miteinander, ist das Ergebnis `1`, wenn beide Bits unterschiedlich sind (`0` und `1`), und `0`, wenn beide gleich sind (`0` und `0` oder `1` und `1`). Der besondere Vorteil: Wendet man `XOR` zweimal mit demselben Wert an, erhält man wieder exakt das Original zurück.

- **ZigZag-Codierung:**
  Ein bijektives Umnummerierungsverfahren, das positive und negative Zahlen abwechselnd auf reine positive Zahlen abbildet (`0 → 0`, `−1 → 1`, `+1 → 2`, `−2 → 3`, `+2 → 4` …), sodass kleine Abweichungen um die Null herum immer kleine Byte-Werte ergeben.


---


### Hinweis zur Dokumentation & Qualitätssicherung

Diese Funktionsreferenz und alle enthaltenen Schaubilder wurden mit größtmöglicher Sorgfalt ausgearbeitet, geprüft und illustriert, um die Funktionsweise von **enshark**  und dem `.esk`-Format verständlich und präzise abzubilden. Da ein solches Projekt kontinuierlich weiterentwickelt wird, lassen sich einzelne Flüchtigkeits-, Darstellungs- oder Beschriftungsfehler trotz sorgfältiger Prüfung nicht vollständig ausschließen.




