pH-Tracy_rp2350
===============

Firmware and hardware design of the 9618S-10D pH electrode direct logger
(Raspberry Pi Pico 2). A HORIBA 9618S-10D micro pH electrode is read directly by an
LMP7721 buffer, two ADS1115 ADCs and a Raspberry Pi Pico 2, which sends the electrode
voltage and the temperature to the PC every 0.1 s. The PC program is **pH-Tracy**.

.. image:: _generated/hardware/ph-tracy.jpg
   :alt: The logger in its case, with the lid off
   :width: 100%

This documentation is free software under the GNU General Public License, version 3
(version 3 only). Copyright (C) 2026-2027 Kazuhiko Sugimoto, Ichiro Terashima.

.. toctree::
   :maxdepth: 2
   :caption: Using the logger

   Overview, building, flashing, commands <_generated/README>

.. toctree::
   :maxdepth: 2
   :caption: Hardware

   Design notes <_generated/hardware/design_notes>
   Board assembly guide <_generated/hardware/assembly_guide>
   Drilling the case <_generated/hardware/case_drilling>

.. toctree::
   :maxdepth: 2
   :caption: Firmware reference

   ph_logger
   ph_test
