.. |matter_name| replace:: Temperature Sensor
.. |matter_type| replace:: sample
.. |matter_dks_thread| replace:: ``nrf52840dk/nrf52840``, ``nrf5340dk/nrf5340/cpuapp``, ``nrf54l15dk/nrf54l15/cpuapp``, ``nrf54l15tag/nrf54l15/cpuapp``, ``nrf54lm20dk/nrf54lm20b/cpuapp``, ``nrf54lm20dk/nrf54lm20a/cpuapp``, ``nrf54lc10dk/nrf54lc10a/cpuapp``, and ``nrf54lm20dongle/nrf54lm20b/cpuapp`` board targets
.. |matter_dks_internal| replace:: nRF54LM20 DK
.. |sample path| replace:: :file:`samples/matter/temperature_sensor`
.. |matter_qr_code_payload| replace:: MT:K.K9042C00KA0648G00
.. |matter_pairing_code| replace:: 34970112332
.. |matter_qr_code_image| image:: /images/matter_qr_code_temperature_sensor.png
                          :width: 200px
                          :alt: QR code for commissioning the temperature sensor device

.. include:: /includes/shortcuts.txt

.. _matter_temperature_sensor_sample:

Matter: Temperature Sensor
##########################

.. contents::
   :local:
   :depth: 2

This sample demonstrates how to use the :ref:`Matter <ug_matter>` application layer to build a device capable of measuring temperature.

.. include:: /includes/introduction/sleep_thread_sed_lit.txt

Requirements
************

The sample supports the following development kits:

.. table-from-sample-yaml::

.. include:: /includes/requirements/thread.txt

Overview
********

The sample uses a real temperature measurement only on the nRF54L15 TAG due to hardware limitations.
On other targets, it simulates temperature measurement following the linearly increasing values from –10 to +30 Celsius degrees.
The measurement results are updated every 10 s and after reaching the maximum value, the temperature drops to the minimum and starts to increase from the beginning.

You can test the device remotely over a Thread network, which requires more devices.

The remote control testing requires a Matter controller that you can configure either on a PC or a mobile device.

.. include:: /includes/overview/matter_quick_start.txt

Temperature Sensor features
===========================

This sample implements the following features:

* :ref:`ICD LIT <matter_temperature_sensor_sample_lit>` - The temperature sensor can be used as an Intermittently Connected Device (ICD) with a :ref:`Long Idle Time (LIT)<ug_matter_device_low_power_icd_sit_lit>`.

Use the ``click to show`` toggle to expand the content.

.. _matter_temperature_sensor_sample_lit:

.. include:: /includes/overview/icd_lit.txt

Configuration
*************

.. include:: /includes/configuration/intro.txt

The |matter_type| supports the following build configurations:

.. include:: /includes/configuration/basic_internal.txt

Advanced configuration options
==============================

.. include:: /includes/configuration/advanced/intro.txt
.. include:: /includes/configuration/advanced/dfu.txt
.. include:: /includes/configuration/advanced/factory_data.txt
.. include:: /includes/configuration/advanced/factory_data_nrf54lm20dongle.txt
.. include:: /includes/configuration/advanced/custom_board.txt
.. include:: /includes/configuration/advanced/internal_memory.txt
.. include:: /includes/configuration/advanced/nfc_commissioning.txt

User interface
**************

.. include:: /includes/interface/intro.txt

.. include:: /includes/interface/interface_table_l15_tag_lm20_dongle.txt

.. include:: /includes/interface/interface.txt

First LED:
   .. include:: /includes/interface/state_led.txt

Second LED:
   The LED starts blinking evenly (500 ms on/500 ms off) when the ``Identify`` command of the Identify cluster is received on the endpoint ``1``.
   You can use the command's argument to specify the duration of the effect.

.. |dongle_short_press| replace:: it functions as the User Active Mode Trigger (UAT) button.

.. tabs::

      .. group-tab:: Other boards

         First Button:
            .. include:: /includes/interface/main_button.txt

         Third Button:
            Functions as the User Active Mode Trigger (UAT) button.
            For more information about Intermittently Connected Devices (ICD) and User Active Mode Trigger, see the :ref:`ug_matter_device_low_power_icd` documentation section.

         .. include:: /includes/interface/segger_usb.txt
         .. include:: /includes/interface/nfc.txt

      .. group-tab:: nRF54L15 TAG

         First Button:
            Depending on how long you press the button:

            * If pressed for less than 1.5 seconds:

               * If the device is not provisioned to the Matter network, it initiates the Simple Management Protocol (SMP) server and Bluetooth LE advertising for Matter commissioning.
                 After that, the Device Firmware Update (DFU) over Bluetooth Low Energy can be started.
                 Bluetooth LE advertising makes the device discoverable over Bluetooth LE for the predefined period of time (1 hour by default).

               * If the device is already provisioned to the Matter network, it re-enables the SMP server.
                 After that, the DFU over Bluetooth Low Energy can be started.

            * If pressed for more than 1.5 seconds, but less than 3 seconds (indicated by rapidly blinking white LED), it functions as the User Active Mode Trigger (UAT) button.
              For more information about Intermittently Connected Devices (ICD) and User Active Mode Trigger, see the :ref:`ug_matter_device_low_power_icd` documentation section.

            * If pressed for more than three seconds, it initiates the factory reset of the device.
              Releasing the button within three seconds of the initiation cancels the factory reset procedure.

      .. group-tab:: nRF54LM20 Dongle

         .. include:: /includes/interface/nrf54lm20dongle.txt

Building and running
********************

.. include:: /includes/building_and_running/intro.txt

|matter_ble_advertising_auto|

Testing
*******

.. include:: /includes/testing/intro.txt

Testing with CHIP Tool
======================

Complete the following steps to test the |matter_name| device using CHIP Tool:

.. |node_id| replace:: 1

.. include:: /includes/testing/1_prepare_matter_network_thread.txt
.. include:: /includes/testing/2_prepare_board_with_dongle.txt
.. include:: /includes/testing/3_commission_thread.txt

.. rst-class:: numbered-step

Read the simulated temperature
------------------------------

To read the simulated temperature, run the following command:

.. parsed-literal::
   :class: highlight

   chip-tool temperaturemeasurement read measured-value |node_id| 1

The received output will look similar to the following:

.. code-block:: console

   [1755081048.320] [99348:99350] [TOO] Endpoint: 1 Cluster: 0x0000_0402 Attribute 0x0000_0000 DataVersion: 1994139940
   [1755081048.320] [99348:99350] [TOO]   MeasuredValue: 9

.. rst-class:: numbered-step

Read the temperature again
--------------------------

 Wait some time, for example 30 s, and read the measured temperature again using the same command as before:

.. parsed-literal::
   :class: highlight

   chip-tool temperaturemeasurement read measured-value |node_id| 1

The received value will be different, for example:

.. code-block:: console

   [1755081048.320] [99348:99350] [TOO] Endpoint: 1 Cluster: 0x0000_0402 Attribute 0x0000_0000 DataVersion: 1994139940
   [1755081048.320] [99348:99350] [TOO]   MeasuredValue: 1200

Testing with Matter Commissioner over NFC
=========================================

.. include:: /includes/testing/nfc_commissioning.txt

Testing with commercial ecosystem
=================================

.. include:: /includes/testing/ecosystem.txt

Dependencies
************

.. include:: /includes/dependencies.txt
