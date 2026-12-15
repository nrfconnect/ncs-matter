.. _release_notes_changelog:

Release notes for |addon| |addon_version|
#########################################

This page tracks changes and updates as compared to the latest official release.
For more information refer to the following section.
For the list of potential issues, see the :ref:`ncs_matter_known_issues` page.

Changelog
*********

* Added nRF54LC10 DK (``nrf54lc10dk/nrf54lc10a/cpuapp``) support to the :ref:`Matter Template <matter_template_sample>`, :ref:`Matter Temperature Sensor <matter_temperature_sensor_sample>`, and :ref:`Matter Smoke CO Alarm <matter_smoke_co_alarm_sample>` samples.

  The nRF54LC10A SoC is experimental and is not listed in Matter certification or platform CID documentation.

* Updated:

  * The |NCS| version to v3.4.2.
  * The ``Nrf::Matter::IdentifyCluster`` class to use the code-driven Matter SDK Identify cluster implementation directly, instead of the legacy ``Identify`` wrapper.
    The cluster is registered automatically when you create an ``Nrf::Matter::IdentifyCluster`` object.
  * The Matter SDK to the ``v1.7-branch`` of the upstream `Matter GitHub repository`_, instead of the |NCS| fork of the Matter SDK.
    See the :ref:`migration_200` page for the steps required to update an existing workspace.
  * The ZAP tool installation directory to :file:`.zap-install` in the |addon| repository, instead of the Matter SDK repository.
    The repository ignores the directory, so the Matter SDK no longer contains untracked files after a build.
    The build system removes the previous installation from the Matter SDK automatically.

* Fixed:

  * The ``TriggerEffect`` command being advertised and accepted when trigger effects are disabled.
    The ``Nrf::Matter::IdentifyCluster`` class now respects the ``IsTriggerEffectEnabled()`` value from ``IdentifyDelegateImplNrf``.

  * The heap corruption and fault during CASE session recovery in the binding handler.

Matter fork
***********

The |addon| no longer uses the |NCS| fork of the Matter SDK.
It uses the Matter SDK from the upstream `Matter GitHub repository`_.
