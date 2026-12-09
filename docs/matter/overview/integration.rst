.. _ug_matter_overview_architecture_integration:

Matter integration in the |NCS|
###############################

.. contents::
   :local:
   :depth: 2

Matter is included in the |NCS| as one of the submodule repositories managed with the `West tool`_ tool, using a `dedicated Matter fork`_.
That is, the code used for the |NCS| and Matter integration is stored in the Matter repository (nRF Connect platform) and is compiled when building one of the available :ref:`matter_samples`.

.. figure:: images/matter_components_integration_ncs.svg
   :alt: A graphical depiction of the |NCS| repository structure

   The |NCS| repository structure

Both instances depend on each other, but their development is independent to ensure that they both support the latest stable version of one another.
The fork is maintained and verified as a part of the |NCS| release process as an OSS repository (see `Repository types`_).

The Matter repository fetched into the fork also includes documentation files.
A selection of these pages is included in the |NCS| documentation under the :ref:`ug_matter` tab.

.. _ug_matter_overview_architecture_integration_stack:

Matter stack in the |NCS|
*************************

Matter is located on the top application layer of the integration model, looking from the networking point of view.
The |NCS| and Zephyr provide the Bluetooth® LE, Thread, and Wi-Fi® stacks, which must be integrated with the Matter stack using a special intermediate layer.
In case of Matter over Thread, the |NCS|'s Multiprotocol Service Layer (MPSL) driver allows running Bluetooth LE and Thread concurrently on the same radio chip.

.. figure:: images/matter_nrfconnect_overview_simplified_ncs.svg
   :alt: nRF Connect platform in Matter

   nRF Connect platform in Matter

For detailed description, see the `Matter nRF Connect platform overview`_ page in the Matter documentation.

.. _ug_matter_overview_architecture_integration_designs:

Matter platform designs (System-on-Chip, multiprotocol)
*******************************************************

Matter in the |NCS| supports the *System-on-Chip, multiprotocol* platform designs, available with the related network stack on Nordic Semiconductor devices in the |NCS|.
For more information about the multiprotocol feature, see `Multiprotocol support`_.

.. _ug_matter_overview_architecture_integration_designs_thread:

Matter over Thread
==================

In this design, the Matter stack, the OpenThread stack, and the Bluetooth LE stack run on a single SoC.

This platform design is suitable for the following development kits:

.. table-from-rows:: /includes/sample_board_rows.txt
   :header: heading
   :rows: nrf52840dk_nrf52840, nrf5340dk_nrf5340_cpuapp, nrf54l15dk_nrf54l15_cpuapp_and_cpuapp_ns, nrf54lm20dk_nrf54lm20a_cpuapp, nrf54lm20dk_nrf54lm20b_cpuapp, nrf7120dk_nrf7120_cpuapp

The design differences between the supported SoCs are the following:

* On the nRF5340, SoC the network core runs both the Bluetooth LE Controller and the 802.15.4 IEEE Radio Driver.
* On the nRF52840, nRF54L15, nRF54LM20, and nRF7120 SoCs, all components are located on the application core.

.. figure:: images/thread/overview/images/thread_platform_design_multi.svg
   :alt: Multiprotocol Thread and Bluetooth LE architecture (nRF52, nRF54L)

   Multiprotocol Thread and Bluetooth LE architecture on nRF52 Series and nRF54L Series devices

.. figure:: images/thread/overview/images/thread_platform_design_nRF53_multi.svg
   :alt: Multiprotocol Thread and Bluetooth LE architecture (nRF53)

   Multiprotocol Thread and Bluetooth LE architecture on nRF53 Series devices

.. _ug_matter_overview_architecture_integration_designs_wifi:

Matter over Wi-Fi
=================

In this design, the Matter stack, the Wi-Fi stack, and the Bluetooth LE stack run on a single SoC.

This platform design is suitable for the following development kits:

.. table-from-rows:: /includes/sample_board_rows.txt
   :header: heading
   :rows: nrf54lm20dk_nrf54lm20a_cpuapp, nrf54lm20dk_nrf54lm20b_cpuapp, nrf7120dk_nrf7120_cpuapp

The Wi-Fi implementation depends on the hardware platform:

* On the nRF7120 SoC, the Wi-Fi radio and the application processor are integrated into a single SoC.
  The Wi-Fi PHY and MAC layers run on the dedicated Wi-Fi subsystem, while the higher networking layers run on the application core.

.. figure:: images/matter_platform_design_7120_wifi.svg
   :alt: Multiprotocol Wi-Fi and Bluetooth LE architecture (nRF7120)

   Multiprotocol Wi-Fi and Bluetooth LE architecture (nRF7120)

* On the nRF54LM20 SoC, the Wi-Fi driver on the application core communicates with the external nRF7002 Wi-Fi 6 companion IC over SPI.
  For the ``nrf54lm20dk/nrf54lm20b/cpuapp`` board target (the ``nrf54lm20a`` SoC variant is also supported), nRF7002 support is added using the ``nrf7002eb2`` shield.

.. figure:: images/matter_platform_design_nRF54lm20_wifi.svg
   :alt: Multiprotocol Wi-Fi and Bluetooth LE architecture (nRF54LM20 with the nRF7002)

   Multiprotocol Wi-Fi and Bluetooth LE architecture (nRF54LM20 with the nRF7002)

.. _ug_matter_overview_architecture_integration_designs_switchable:

Switchable Matter over Wi-Fi and Matter over Thread
===================================================

In this design, the Matter stack, the OpenThread stack, the Wi-Fi stack, and the Bluetooth LE stack run on a single SoC.
For an example of how this design works, see the `nRF Door Lock and Access Control Add-on`_.
This platform design is suitable for the following development kits:

.. table-from-rows:: /includes/sample_board_rows.txt
   :header: heading
   :rows: nrf54lm20dk_nrf54lm20a_cpuapp, nrf54lm20dk_nrf54lm20b_cpuapp

This design is only available for the ``nrf54lm20dk/nrf54lm20b/cpuapp`` board target (``nrf54lm20a`` is also supported).
The Wi-Fi driver on the application core communicates through SPI with the external nRF7002-EB II shield, which works as the Wi-Fi 6 Companion IC.

.. figure:: images/matter_platform_design_nRF54lm20_wifi_switching.svg
   :alt: Multiprotocol Wi-Fi/Thread and Bluetooth LE architecture (nRF54LM20 with the nRF7002-EB II shield as the Wi-Fi 6 Companion IC)

   Multiprotocol Wi-Fi/Thread and Bluetooth LE architecture (nRF54LM20 with the nRF7002-EB II shield as the Wi-Fi 6 Companion IC)
