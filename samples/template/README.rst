.. |matter_name| replace:: Template
.. |matter_type| replace:: sample
.. |matter_dks_thread| replace:: ``nrf52840dk/nrf52840``, ``nrf5340dk/nrf5340/cpuapp``, ``nrf54l15dk/nrf54l15/cpuapp``, ``nrf54l15tag/nrf54l15/cpuapp``, ``nrf54lm20dk/nrf54lm20b/cpuapp``, ``nrf54lm20dk/nrf54lm20a/cpuapp``, ``nrf54lc10dk/nrf54lc10a/cpuapp``, and ``nrf54lm20dongle/nrf54lm20b/cpuapp`` board targets
.. |matter_dks_wifi| replace:: ``nrf54lm20dk/nrf54lm20b/cpuapp`` and ``nrf54lm20dk/nrf54lm20a/cpuapp`` board targets with the ``nrf7002eb2`` shield attached
.. |matter_dks_internal| replace:: nRF54LM20 DK and nRF54L15 DK
.. |matter_dks_tfm| replace:: ``nrf54l15dk/nrf54l15/cpuapp`` board target
.. |sample path| replace:: :file:`samples/matter/template`
.. |matter_qr_code_payload| replace:: MT:K.K9042C00KA0648G00
.. |matter_pairing_code| replace:: 34970112332
.. |matter_qr_code_image| image:: /images/matter_qr_code_template_sample.png
                          :width: 200px
                          :alt: QR code for commissioning the template device

.. include:: /includes/shortcuts.txt

.. _matter_template_sample:

Matter: Template
################

.. contents::
   :local:
   :depth: 2

This sample demonstrates a minimal implementation of the :ref:`Matter <ug_matter>` application layer.
This basic implementation enables the commissioning on the device, which allows it to join a Matter network built on top of a low-power, 802.15.4 Thread network or on top of a Wi-Fi® network.

.. include:: /includes/introduction/no_sleep_thread_mtd_wifi.txt

Requirements
************

The sample supports the following development kits:

.. table-from-sample-yaml::

.. include:: /includes/requirements/thread_wifi.txt
.. include:: /includes/requirements/hardware.txt

Overview
********

The sample starts the Bluetooth® LE advertising automatically and prepares the Matter device for commissioning into a Matter-enabled Thread network.
The sample uses an LED to show the state of the connection.

Configuration
*************

.. include:: /includes/configuration/intro.txt

The |matter_type| supports the following build configurations:

.. include:: /includes/configuration/basic_internal_l15_tag.txt

Advanced configuration options
==============================

.. include:: /includes/configuration/advanced/intro.txt

.. include:: /includes/configuration/advanced/dfu.txt
.. include:: /includes/configuration/advanced/tfm.txt
.. include:: /includes/configuration/advanced/factory_data.txt
.. include:: /includes/configuration/advanced/factory_data_nrf54lm20dongle.txt
.. include:: /includes/configuration/advanced/custom_board.txt
.. include:: /includes/configuration/advanced/internal_memory.txt
.. include:: /includes/configuration/advanced/nfc_commissioning.txt


User interface
**************

.. include:: /includes/interface/intro.txt

.. include:: /includes/interface/interface_table_70dk_l15_tag_lm20_dongle.txt

.. include:: /includes/interface/interface.txt

First LED:
   .. include:: /includes/interface/state_led.txt

.. |dongle_short_press| replace:: the sample takes no action.

.. tabs::

   .. group-tab:: Other boards

      First Button:
         .. include:: /includes/interface/main_button.txt

      .. include:: /includes/interface/segger_usb.txt

   .. group-tab:: nRF54LM20 Dongle

      .. include:: /includes/interface/nrf54lm20dongle.txt

Building and running
********************

.. include:: /includes/building_and_running/intro.txt

|matter_ble_advertising_auto|

Advanced building options
=========================

.. include:: /includes/building_and_running/advanced/building_nrf54lm20dk_7002eb2.txt
.. include:: /includes/building_and_running/advanced/wifi_flash.txt

Testing
*******

.. include:: /includes/testing/intro.txt

Testing with CHIP Tool
======================

Complete the following steps to test the |matter_name| device using CHIP Tool:

.. |node_id| replace:: 1

.. include:: /includes/testing/1_prepare_matter_network_thread_wifi.txt
.. include:: /includes/testing/2_prepare_board_with_dongle.txt
.. include:: /includes/testing/3_commission_thread_wifi.txt

.. rst-class:: numbered-step

Read basic information
----------------------

To see if the communication with the device is working, run the following command to read the basic information from the device:

.. code-block:: console

   chip-tool basicinformation read product-id |node_id| 0

See the output and verify that the product ID is set to ``32768`` (0x8000 in hexadecimal).

Testing with Matter Commissioner over NFC
=========================================

.. include:: /includes/testing/nfc_commissioning.txt

Testing with commercial ecosystem
=================================

.. note::

   |sample_not_in_ecosystem|

.. include:: /includes/testing/ecosystem.txt

Dependencies
************

.. include:: /includes/dependencies.txt
