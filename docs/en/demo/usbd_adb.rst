ADB Device
=================

For the ADB device example, see ``demo/adb_template.c``. Initialize it as follows.

.. code-block:: C

    cherryadb_init(0, xxxxx);

If using rt-thread, you also need to enable adb device in menuconfig.

.. figure:: img/rtt_adb_shell1.png

Using the shell
---------------

The example supports **cherrysh** and **RT-Thread msh** by default. Supply a platform adapter when using another shell.

.. note:: To use cherrysh, add ``class/adb/usbd_adb_cherrysh.c`` to the build.

Using ADB sync
--------------

The example supports **FatFs** and **RT-Thread DFS** by default. With FatFs, mount the filesystem at ``/`` before initialization. See ``platform/fatfs/vfs_fatfs_port.c``.

.. note:: To use ADB sync with FatFs, add ``class/adb/usbd_adb_sync.c`` and ``platform/fatfs/vfs_fatfs_port.c`` to the build.

Exiting ADB
--------------

- When using **cherrysh**, input ``exit`` to exit adb mode
- When using **msh**, you need to input ``adb_exit`` in **msh** to exit adb mode

.. figure:: img/cherryadb.png

.. figure:: img/rtt_adb_shell2.png
