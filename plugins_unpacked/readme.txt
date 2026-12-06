************************************************************
*   bilingual readme for Waldorf AFB16 analog filterbank   *
*      zweisprachige Informationen zum Waldorf AFB16       *
************************************************************


Driver installation
====================
Power up both you computer and the AFB16, connect AFB16 to a
free USB 2.0 Port of your computer using a High-Speed USB cable.
The computer now identifies the AFB16 and installs driver and 
control panel from the CD. Perhaps Windows needs your help to
locate the driver folder, please be so kind and direct it to the
"driver" folder on the AFB16 CD.

Treiberinstallation
===================
Schalten Sie Computer und AFB16 an, verbinden Sie AFB16 mit einem
freien USB 2.0 Port des Computers mit einem High-Speed USB Kabel
und folgen Sie den weiteren Anweisungen, nachedem die Hardware
erkannt wurde. Stellen Sie sicher dass sich die AFB16 CD im 
Laufwerk befindet, eventuell ist es vonnöten, Windows den Ort des
Treibers anzugeben, Seien Sie in diesem Falle so nett und wählen
Sie hierzu das Verzeichns "driver" auf der AFB16 CD aus.


Tuning & calibrating
====================
Before using the AFB16, you should first calibrate and tune the 
filters using the AFB16 control panel, this is usually located 
here: Start->Settings->Control Panel->AFB16 Control Panel

Stimmen und kalibrieren
=======================
Vor dem ersten Gebrauch sollten Sie die Filter erst einmal stimmen
und kalibrieren, wählen Sie hierzu bitte das AFB16 Control Panel an,
dieses erreichen Sie normalerweise hier:
Start->Einstellungen->Systemsteuerung->AFB16 Control Panel


Latency
=======
Depending on your Soundcard, you will need to adjust the 
latency for the AFB16 using the above mentioned control
panel. Just adjust the slider to a position where no more
clicks are audible from the AFB16 output, preferably with
a large number of filters in use. This is indicated by the
16 LEDs on the AFB16 front panel. Please leave the button
named "look ahead" checked.

Latenz
======
Sie sollten die Latenz der AFB16 an Ihre Soundkarte anpassen,
nutzen Sie hierzu das bereits erwähnte AFB16 Control Panel.
Stellen Sie einen Wert ein, bei dem auch unter Vollauslastung
aller Filter der AFB16 keine hörbaren Klickgeräusche stören.
Die Auslastung der einzelnen Filter erkennen Sie an den 16
Leuchtdioden der AFB. Das Kästchen "Look ahead" sollte auf
jeden Fall aktiviert bleiben.


Known Issues
============
 - The SiS 7001 USB Controller refuses to operate with the AFB16,
   we will further investigate this and hope to get a solution
   for this.
 - The AFB16 needs Windows XP Service Pack 1 or Servie Pack 1a,
   previous versions could not handle isochronous USB 2.0 transfer
   properly.

Bekannte Probleme
=================
 - Der SiS 7001 USB Controller kooperiert nicht mit der AFB16,
   wir werden dies wieterhin untersuchen und hoffen hierfür
   bald eine Lösung parat zu haben.
 - Die AFB16 benötigt Win XP Service Pack 1 oder Service Pack 1a,
   frühere Versionen hatten Probleme mit isochronem USB Transfer.    


rot
===
 - When you create a new instance, the rot plug-in might activate 
   "Clock Offset". If that happens, leave it on. This happens because  
   the host is recognized as not sending timing information with 
   correct latency compensation. Known hosts that send timing 
   information without latency compensation:
   * Steinberg Cubase VST and all derivates
   * Steinberg Cubase SX V1.x
   * Steinberg Nuendo V1.x
   If you find other hosts where the rot step sequencer is offset by a 
   certain number of steps, please take the time and write us an e-mail 
   which host is affected. We will then include this host in the "clock
   offset inquiry" routine in rot. We will continually test other hosts 
   and new versions of tested hosts to update the "clock offset inquiry".

rot
===
 - Beim Start einer neuen Instanz wird das rot Plug-In eventuell den
   "Clock Offset" aktivieren. Der Host sendet in diesem Falle keine
   Latenzkompensierte Timing Information, rot kompensiert dies falls
   "Clock Offset" angeschaltet ist. Bekannte Hosts die dieses Verhalten
   zeigen:
   * Steinberg Cubase VST und alle Derivate
   * Steinberg Cubase SX V1.x
   * Steinberg Nuendo V1.x
   Falls Sie weitere Hosts entdecken, die dasselbe Verhalten zeigen,
   teilen Sie uns dies bitte per E-mail mit, wir werden rot dann
   speziell auch and diesen Host anpassen.
   
	
PPG red
=======
 - Some hosts don't offer latency compensation on VST Instruments. 
   Therefore, we have implemented a latency display in milliseconds into
   the PPG red's about box. Please adjust the delay of the tracks that 
   send MIDI data to the PPG red accordingly. If the PPG red reports a
   latency of i.e. 100ms, set the MIDI track delay to -100ms.
   Known hosts that have no latency compensation for VST Instruments:
   * Steinberg Cubase VST and all derivates
   * Steinberg Cubase SX V1.x
   * Steinberg Nuendo V1.x
   If you find other hosts that have no latency compensation for VST 
   Instruments, please take the time and write us an e-mail which host 
   is affected. We will then include this host in this readme. We will
   continually test other hosts and new versions of tested hosts to 
   update this list. 

PPG red
=======
 - Einige Hostapplikationen bieten keine Latenzkompensation für VST
   Instrumente, als Lösung hierfür haben wir eine Anzeige der Latenz
   in der PPG red About-Box eingerichtet. Stellen Sie bitte das Delay
   der PPG red Tracks entsprechend ein. Wird z.B. eine Latenz von 100ms
   angezeigt, so stellen Sie ein Delay von -100 ms ein.
   Bekannte Hostapplikationen die dieses Verhalten zeigen:
   * Steinberg Cubase VST und alle Derivate
   * Steinberg Cubase SX V1.x
   * Steinberg Nuendo V1.x
  Falls Sie weitere Hosts entdecken, die dasselbe Verhalten zeigen,
  teilen Sie uns dies bitte per E-mail mit, wir werden PPG red dann
  speziell auch and diesen Host anpassen.


Upgrades
========
Software and firmware for AFB16 will be available for download
from our website http://www.waldorf-music.de

Aufrüstung
==========
Software und Firmware für die AFB16 steht zu herunterladen
auf unserer Website bereit. http://www.waldorf-music.de


SDK
===
Die Filter des AFB16 können auch in Software von Drittanbietern
benutzt werden, um das hierzu benötigte SDK erhalten schicken Sie
bitte eine Email an afbsdk@waldorf-music.de

SDK
===
The filters of AFB16 are open to 3rd party products, to get the
required SDK please send an email to afbsdk@waldorf-music.de


Your Waldorf Team
