:orphan:

.. _migration_200:

Migration notes for |addon| v2.0.0
##################################

.. contents::
   :local:
   :depth: 3

This document describes changes required or recommended for migrating your Matter application from |addon| v1.0.0 to v2.0.0.

.. _migration_200_required:

Required changes
****************

The following changes are mandatory to make your application work in the same way as in previous releases.

Matter SDK from the upstream repository
=======================================

.. toggle::

   The |addon| manifest no longer uses the |NCS| fork of the Matter SDK.
   The ``matter`` project in the :file:`west.yml` file points to the ``v1.7-branch`` branch of the upstream `Matter GitHub repository`_.
   The project keeps the :file:`modules/lib/matter` path, and the Zephyr module keeps the ``connectedhomeip`` name, so the ``ZEPHYR_CONNECTEDHOMEIP_MODULE_DIR`` variable still points to the Matter SDK.

   To update an existing workspace, complete the following steps:

   1. If you have local changes in the :file:`modules/lib/matter` directory, rebase them on top of the upstream ``v1.7-branch`` branch.
      Changes that are based on the |NCS| fork might not apply to the upstream repository.
   #. Update the workspace:

      .. code-block:: console

         west update

   #. Build your application with a pristine build directory, for example by passing the ``-p`` option to the ``west build`` command.

ZAP tool installation directory
===============================

.. toggle::

   The ``west zap-*`` commands and the build system install the ZAP tool into the :file:`.zap-install` directory in the |addon| repository, for example :file:`ncs-matter/.zap-install`.
   Previously, the ZAP tool was installed into the :file:`.zap-install` directory in the Matter SDK, that is :file:`modules/lib/matter/.zap-install`, where it was reported as an untracked directory.

   The build system removes the previous installation from the Matter SDK when it installs the ZAP tool automatically.
   If you added the previous directory to :envvar:`PATH` or set :kconfig:option:`CONFIG_MATTER_ZAP_CLI_INSTALL_PATH` to it, update the path to point to the new directory:

   .. code-block:: console

      export PATH="${ZEPHYR_BASE}/../ncs-matter/.zap-install:${PATH}"

Build-time ZAP code generation
==============================

.. toggle::

   The |addon| samples no longer include pre-generated ZAP output under :file:`zap-generated/` in the sample source tree.
   By default, ZAP artifacts are generated automatically during the build.

   The default Kconfig option is :kconfig:option:`CONFIG_MATTER_ZAP_GENERATION_BUILD_TIME`.
   No other source changes are required when you adopt this mode.

   .. important::

      On the first build of a sample, the build system downloads and installs the ZAP tool into the |addon| :file:`.zap-install` directory.
      This happens automatically when :kconfig:option:`CONFIG_MATTER_ZAP_CLI_INSTALL_PATH` is empty and ``zap-cli`` is not already available on :envvar:`PATH`.
      The download runs once for each Matter SDK revision.
      Later builds reuse the installed tool.

   You can provide ``zap-cli`` in one of the following ways:

   * Leave both :envvar:`PATH` and :kconfig:option:`CONFIG_MATTER_ZAP_CLI_INSTALL_PATH` unset and let the build system install ZAP automatically (recommended for most users).
   * Add the |addon| :file:`.zap-install` directory to :envvar:`PATH` before building.
   * Set :kconfig:option:`CONFIG_MATTER_ZAP_CLI_INSTALL_PATH` to the directory that contains ``zap-cli``.

   .. rubric:: Automatic ZAP installation (default)

   .. tabs::

      .. group-tab:: |nRFVSC|

         Build the application as usual.
         On the first build, the build system downloads and installs the ZAP tool automatically.
         No extra configuration is required.

         See `How to work with build configurations`_ in the |nRFVSC| documentation for more information.

      .. group-tab:: Command line

         Build the sample from the command line.
         On the first build, the build system downloads and installs the ZAP tool automatically.

         .. code-block:: console

            west build -b nrf52840dk/nrf52840

   .. rubric:: Provide ``zap-cli`` on :envvar:`PATH`

   .. tabs::

      .. group-tab:: |nRFVSC|

         Before building, add the |addon| :file:`.zap-install` directory to :envvar:`PATH` in the terminal session used by the extension, then build the application as usual.

         .. code-block:: console

            export PATH="${ZEPHYR_BASE}/../ncs-matter/.zap-install:${PATH}"

         Alternatively, add the same export to your shell startup file so it applies to every |nRFVSC| terminal session.

      .. group-tab:: Command line

         Export the |addon| :file:`.zap-install` directory on :envvar:`PATH`, then build the sample:

         .. code-block:: console

            export PATH="${ZEPHYR_BASE}/../ncs-matter/.zap-install:${PATH}"
            west build -b nrf52840dk/nrf52840

   .. rubric:: Provide an explicit ZAP install path

   .. tabs::

      .. group-tab:: |nRFVSC|

         Add :kconfig:option:`CONFIG_MATTER_ZAP_CLI_INSTALL_PATH` to the build configuration's :guilabel:`Extra CMake arguments`, pointing to the directory that contains ``zap-cli``.
         Rebuild the configuration after adding the argument.

         See `How to work with build configurations`_ in the |nRFVSC| documentation for more information.

      .. group-tab:: Command line

         Pass the install path as a CMake argument when building:

         .. code-block:: console

            west build -b nrf52840dk/nrf52840 -- -DCONFIG_MATTER_ZAP_CLI_INSTALL_PATH=\"${ZEPHYR_BASE}/../ncs-matter/.zap-install\"

.. _migration_200_recommended:

Recommended changes
*******************

The following changes are not mandatory, but improve your workflow when migrating.

Continue using the legacy static ZAP workflow
=============================================

.. toggle::

   If you prefer to keep generating ZAP output manually and checking it into your project, select the legacy mode in Kconfig:

   * Set :kconfig:option:`CONFIG_MATTER_ZAP_GENERATION_STATIC` to ``y``.

   Apart from this Kconfig change, your existing workflow stays the same.
   You still generate C++ files with the Matter west commands described on the :ref:`ug_matter_gs_tools_matter_west_commands` page:

   * :ref:`ug_matter_gs_tools_matter_west_commands_zap_tool_gui` - Edit the :file:`.zap` file.
   * :ref:`ug_matter_gs_tools_matter_west_commands_zap_tool_generate` - Generate the :file:`zap-generated/` directory.

   .. tabs::

      .. group-tab:: |nRFVSC|

         1. Open the :guilabel:`Kconfig` configuration for your build configuration.
         2. Search for ``MATTER_ZAP_GENERATION`` and enable :kconfig:option:`CONFIG_MATTER_ZAP_GENERATION_STATIC`.
         3. Rebuild the application.
         4. After editing the :file:`.zap` file, open a terminal with the toolchain environment and run:

            .. code-block:: console

               west zap-generate

      .. group-tab:: Command line

         Add the following options to :file:`prj.conf` file, or pass them as CMake arguments:

         .. code-block:: none

            CONFIG_MATTER_ZAP_GENERATION_STATIC=y

         After editing the :file:`.zap` file, generate the output files:

         .. code-block:: console

            west zap-generate

   The generated files are written to :file:`zap-generated/` directory next to the :file:`.zap` file unless you pass the ``--output`` parameter.

   .. note::

      When using static generation, you are responsible for re-running ``west zap-generate`` after every change in the :file:`.zap` file and for keeping the generated files in version control.

Remove checked-in :file:`zap-generated/` directories
=====================================================

.. toggle::

   If you switch to build-time generation, delete any :file:`zap-generated/` directories from your application source tree.
   They are recreated in the build directory during compilation and no longer need to be stored in the repository.
