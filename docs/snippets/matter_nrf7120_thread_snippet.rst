.. _snippet_matter_nrf7120_thread:

Matter nRF7120 Thread snippet (matter-nrf7120-thread)
#####################################################

.. contents::
   :local:
   :depth: 2

To build with this snippet, follow the instructions in the `Using snippets`_ page.

.. tabs::

   .. group-tab:: |nRFVSC|

      When using |nRFVSC| select the ``matter-nrf7120-thread`` snippet from the list in the :guilabel:`Snippets` menu.

   .. group-tab:: Command line

      When building with west, run the following command:

      .. parsed-literal::
         :class: highlight

         west build -b nrf7120dk/nrf7120/cpuapp -S matter-nrf7120-thread

Overview
********

The Matter nRF7120 Thread snippet selects Matter over Thread instead of the default Matter over Wi-Fi for samples that support both transports on the nRF7120 DK.

The snippet sets the :kconfig:option:`SB_CONFIG_MATTER_NRF7120_THREAD` sysbuild Kconfig option to ``y``.
As a result, sysbuild applies the following changes to the application image:

  * Sets the :kconfig:option:`CONFIG_CHIP_WIFI` Kconfig option to ``n``.
  * Disables the ``wifi`` devicetree node.
  * Skips the nRF7120 Wi-Fi firmware patch.

Samples that support only Matter over Thread on the nRF7120 DK select Thread automatically, so you do not need this snippet for them.
For the list of samples that support each transport, see :ref:`ncs_matter_nrf7120_preview`.

.. note::

   The snippet modifies the sysbuild configuration.
   Apply it to the whole build using the ``-S`` west option or the ``SNIPPET`` CMake variable, not to a single image using the ``<project_name>_SNIPPET`` variable.
   Use a pristine build when switching between Wi-Fi and Thread.

Requirements
************

You can use this snippet only with the ``nrf7120dk/nrf7120/cpuapp`` board target and samples that support both Matter over Wi-Fi and Matter over Thread on the nRF7120 DK.
