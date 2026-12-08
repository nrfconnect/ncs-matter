.. _release_notes_changelog:

Release notes for |addon| |addon_version|
#########################################

This page tracks changes and updates as compared to the latest official release.
For more information refer to the following section.
For the list of potential issues, see the :ref:`ncs_matter_known_issues` page.

Changelog
*********

* Updated:

  * The |NCS| version to v3.4.2.
  * The ``Nrf::Matter::IdentifyCluster`` class to use the code-driven Matter SDK Identify cluster implementation directly, instead of the legacy ``Identify`` wrapper.
    The cluster is registered automatically when you create an ``Nrf::Matter::IdentifyCluster`` object.
  * The Matter SDK to the ``v1.7-branch`` branch of the upstream `Matter GitHub repository`_, instead of the |NCS| fork of the Matter SDK.
    See the :ref:`migration_200` page for the steps required to update an existing workspace.
  * The ZAP tool installation directory to :file:`.zap-install` in the |addon| repository, instead of the Matter SDK repository.
    The repository ignores the directory, so the Matter SDK no longer contains untracked files after a build.
    The build system removes the previous installation from the Matter SDK automatically.

* Added:

  * The :kconfig:option:`CONFIG_MATTER_GN_INSTALL` Kconfig option, enabled by default.
    If the GN version found in the ``PATH`` is older than the version required by the Matter SDK (at least 2211), the build system downloads the GN version used by the Matter SDK into the :file:`.gn-install` directory in the |addon| repository.
    The |NCS| toolchain does not have to be modified to build with a Matter SDK version that requires a newer GN.

* Fixed:

  * The ``TriggerEffect`` command being advertised and accepted when trigger effects are disabled.
    The ``Nrf::Matter::IdentifyCluster`` class now respects the ``IsTriggerEffectEnabled()`` value from ``IdentifyDelegateImplNrf``.

  * The heap corruption and fault during CASE session recovery in the binding handler.

Matter fork
***********

The |addon| no longer uses the |NCS| fork of the Matter SDK.
It uses the Matter SDK from the upstream `Matter GitHub repository`_.
