.. _release_notes_changelog:

Release notes for |addon| |addon_version|
#########################################

This page tracks changes and updates as compared to the latest official release.
For more information refer to the following section.
For the list of potential issues, see the :ref:`ncs_matter_known_issues` page.

If you maintain a custom Matter application or board configuration based on |addon| v1.x, see :ref:`migration_200` before upgrading to v2.0.0.

Changelog
*********

* Added nRF54LC10 DK (``nrf54lc10dk/nrf54lc10a/cpuapp``) support to the :ref:`Matter Template <matter_template_sample>`, :ref:`Matter Temperature Sensor <matter_temperature_sensor_sample>`, and :ref:`Matter Smoke CO Alarm <matter_smoke_co_alarm_sample>` samples.

  The nRF54LC10A SoC is experimental and is not listed in Matter certification or platform CID documentation.

* Updated:

  * The |NCS| version to v3.4.2.
  * The ``Nrf::Matter::IdentifyCluster`` class to use the code-driven Matter SDK Identify cluster implementation directly, instead of the legacy ``Identify`` wrapper.
    The cluster is registered automatically when you create an ``Nrf::Matter::IdentifyCluster`` object.
  * By moving the sample partition layout DTSI files from :file:`dts/` to :file:`dts/matter/`.
    Board overlays must include them with the ``matter/`` devicetree prefix (for example, ``#include <matter/nrf52840_partitions.dtsi>``).
    See :ref:`migration_200_partition_dtsi` for the required update steps.

* Fixed:

  * The ``TriggerEffect`` command being advertised and accepted when trigger effects are disabled.
    The ``Nrf::Matter::IdentifyCluster`` class now respects the ``IsTriggerEffectEnabled()`` value from ``IdentifyDelegateImplNrf``.

  * The heap corruption and fault during CASE session recovery in the binding handler.

Matter fork
***********

|no_changes_yet_note|
