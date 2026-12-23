.. _release_notes_changelog:

Release notes for |addon| |addon_version|
#########################################

This page tracks changes and updates as compared to the latest official release.
For more information refer to the following section.
For the list of potential issues, see the :ref:`ncs_matter_known_issues` page.

Changelog
*********

* Added:

  * nRF54LC10 DK (``nrf54lc10dk/nrf54lc10a/cpuapp``) support to the :ref:`Matter Template <matter_template_sample>`, :ref:`Matter Temperature Sensor <matter_temperature_sensor_sample>`, and :ref:`Matter Smoke CO Alarm <matter_smoke_co_alarm_sample>` samples.
    The nRF54LC10A SoC is experimental and is not listed in Matter certification or platform CID documentation.

  * Matter over Thread support for the nRF54LM20 Dongle (``nrf54lm20dongle/nrf54lm20b/cpuapp``) to the :ref:`Matter Light Bulb <matter_light_bulb_sample>`, :ref:`Matter Light Switch <matter_light_switch_sample>`, :ref:`Matter Manufacturer Specific <matter_manufacturer_specific_sample>`, :ref:`Matter Temperature Sensor <matter_temperature_sensor_sample>`, and :ref:`Matter Template <matter_template_sample>` samples.

* Updated:

  * The |NCS| version to v3.4.2.
  * The ``Nrf::Matter::IdentifyCluster`` class to use the code-driven Matter SDK Identify cluster implementation directly, instead of the legacy ``Identify`` wrapper.
    The cluster is registered automatically when you create an ``Nrf::Matter::IdentifyCluster`` object.

* Fixed:

  * The ``TriggerEffect`` command being advertised and accepted when trigger effects are disabled.
    The ``Nrf::Matter::IdentifyCluster`` class now respects the ``IsTriggerEffectEnabled()`` value from ``IdentifyDelegateImplNrf``.

  * The heap corruption and fault during CASE session recovery in the binding handler.

Matter fork
***********

|no_changes_yet_note|
