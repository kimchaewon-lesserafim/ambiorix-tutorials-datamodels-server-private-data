# Ambiorix Data Models - Private Data

[[_TOC_]]

## Introduction

A data model containing a hierarchical tree of objects (nodes), where each object contains a set of parameters can be used to store configuration options or to represent the current state of a service or application.

Client applications can interact with such a data model to change the configuration or to query the current state.

Often these services keep internal data structures, that are not exposed in the public data model. These private data structures can be system specific, like network interface data structures, process data structures etc.

The service or application can `attach` these data sturctures to the data model objects or even to data model parameters, for easy and quick access. 

## Goal

Learn how to store and connect private data structures to data model objects.

## Prerequisites

- You finished the [Component Structure](https://gitlab.com/prpl-foundation/components/ambiorix/tutorials/build-debug/component-structure/-/blob/main/README.md) tutorial
- You finished the [RPC methods](https://gitlab.com/prpl-foundation/components/ambiorix/tutorials/datamodels/server/rpc-methods/-/blob/main/README.md) tutorial

## Private Data

This tutorial will create a data model that can launch child processes, and the C data structure that manages the child process is attached to the object instances that represent the current state of the child process.

The Ambiorix library [libamxp](https://gitlab.com/prpl-foundation/components/ambiorix/libraries/libamxp) provides an API that helps in launching and monitoring child processes. The [process control](http://sah2artifactory01.be.softathome.com:10000/documentation/ambiorix/libraries/libamxp/master/d9/db3/a00066.html) and [Subprocess](http://sah2artifactory01.be.softathome.com:10000/documentation/ambiorix/libraries/libamxp/master/d6/d2c/a00072.html) API. These API's work with the C data structure [amxp_proc_ctrl_t](http://sah2artifactory01.be.softathome.com:10000/documentation/ambiorix/libraries/libamxp/main/d4/d63/a00082.html), which is defined in libamxp.  

### Creating A Child Process

Creating, launcing and stopping a child process using the process control API is straight forward using the following methods:

```C
int amxp_proc_ctrl_new(amxp_proc_ctrl_t** proc, amxp_proc_ctrl_cmd_t cmd_build_fn);
int amxp_proc_ctrl_start(amxp_proc_ctrl_t* proc, uint32_t minutes, amxc_var_t* settings);
int amxp_proc_ctrl_stop(amxp_proc_ctrl_t* proc);
```

The first one will allocate and initializes an `amxp_proc_ctrl_t` structure, the second will launch the child-process and the last one will stop it.

### Tracking Child Process State

The parent process needs to track the state of it's started child-processes, and needs to know when it has stopped for wathever reason. The linux system will send a signal [SIGCHLD](https://man7.org/linux/man-pages/man7/signal.7.html). When using [amxrt](https://gitlab.com/prpl-foundation/components/ambiorix/applications/amxrt) this signal can be monitored by enabling it in the `%config` section of the main odl file:

```odl
%config {
    ...

    system-signals = [ 17 ]; // enable SIGCHILD

    ...
}
```

The `amxp process control` implementation will translate this system signal to the Ambiorix signal `proc:stopped`, which is passed to the even loop and can be handled by connecting a `slot` callback function to it. More information about Ambiorix signal/slot mechanism can be found in the document [signal/slot](https://gitlab.com/prpl-foundation/components/ambiorix/libraries/libamxp/-/.
blob/master/doc/signal_slot.md).

All you need to do is add the Ambiorix signal `proc:stopped` to the global Ambiorix signal manager and connect a `slot` callback function to it. This is done in the function `launcher_init` which can be found in `launcher_main.c`.


```C
static int launcher_init(amxd_dm_t* dm, amxo_parser_t* parser) {
    ...

    amxp_sigmngr_add_signal(NULL, "proc:stopped");
    amxp_slot_connect(NULL, "proc:stopped", NULL, launcher_proc_stopped, NULL);

    ...
}
```

### The Launcher Data Model

Now that we know how to create, start, stop and monitor a child process, it is time to define a simple data model.

```odl
%define {
    %persistent object Launcher {

        %persistent object Application[] {
            on action destroy call cleanup_proc_ctrl;

            %persistent ssv_string Command;
            string Status = "Idle" {
                on action validate call check_enum
                    ["Idle", "Running", "Stopped"];
            }
            %read-only uint32 PID = 0;
            %read-only int32 ExitCode = 0;

            bool start();
            bool stop();
        }
    }
}
```

The above definition can be found in the file `launcher_definition.odl`. The `Launcher` object contains a multi-instance object `Application` where a space separated string is defined that will contain the command that must be executed. This command can be anything and will have the same format as you use in the shell.

Example:

```bash
root@3263f0f79744:/home/sah4009/development/ambiorix# ls -la
total 52
drwxr-xr-x 13 sah4009 normal_users 4096 Feb  8 08:47 .
drwxr-xr-x 11 sah4009 normal_users 4096 Feb 18 04:51 ..
drwxr-xr-x  7 sah4009 normal_users 4096 Feb  8 08:42 .repo
drwxr-xr-x  2 root    root         4096 Oct  3  2021 .vscode
drwxr-xr-x  5 sah4009 normal_users 4096 Feb  4 07:04 ambiorix
drwxr-xr-x  9 sah4009 normal_users 4096 Sep 30  2021 applications
drwxr-xr-x  4 sah4009 normal_users 4096 Feb  8 08:47 bindings
drwxr-xr-x  5 sah4009 normal_users 4096 Sep 30  2021 bus_adaptors
drwxr-xr-x  4 sah4009 normal_users 4096 Sep 30  2021 cli_extensions
drwxr-xr-x  5 sah4009 normal_users 4096 Sep 30  2021 dockers
drwxr-xr-x  7 sah4009 normal_users 4096 Feb  8 08:47 examples
drwxr-xr-x 12 sah4009 normal_users 4096 Feb  8 08:48 libraries
drwxr-xr-x  3 sah4009 normal_users 4096 Oct  3 19:13 tools
```

Using the data model definition it is possible to create an instance of the `Application` object and set the command to `ls -la`.

```
root@3263f0f79744:/# ubus call Launcher.Application.1 _get
{
        "Launcher.Application.1.": {
                "PID": 0,
                "Command": "ls -la",
                "Status": "Idle",
                "ExitCode": 0
        }
}
```

Or with the tool ubus-cli:

```sah4009 - ubus: - [ubus-cli] (0)
 > Launcher.Application.1.?
Launcher.Application.1.
Launcher.Application.1.Command="ls -la"
Launcher.Application.1.ExitCode=0
Launcher.Application.1.PID=0
Launcher.Application.1.Status="Idle"
```

Calling the RPC method `Launcher.Application.1.start()` should launch the command. To launch the command a `amxp_proc_ctrl_t` structure must be allocated. This allocated structure can the be attached to the instance object. Each object in the data model has a member called `priv`, which is a void pointer and can contain any arbitrarry pointer. The 

## References

- Tutorial: Component Structure<br>
https://gitlab.com/prpl-foundation/components/ambiorix/tutorials/build-debug/component-structure/-/blob/main/README.md
- Tutorial: RPC Methods<br>
https://gitlab.com/prpl-foundation/components/ambiorix/tutorials/datamodels/server/rpc-methods/-/blob/main/README.md
- Library libamxp<br>
https://gitlab.com/prpl-foundation/components/ambiorix/libraries/libamxp
- libamxp: process control<br>
http://sah2artifactory01.be.softathome.com:10000/documentation/ambiorix/libraries/libamxp/master/d9/db3/a00066.html
- libamxp: subprocess<br>
http://sah2artifactory01.be.softathome.com:10000/documentation/ambiorix/libraries/libamxp/master/d6/d2c/a00072.html
- Linux signals<br>
https://man7.org/linux/man-pages/man7/signal.7.html
- Application: amxrt<br>
https://gitlab.com/prpl-foundation/components/ambiorix/applications/amxrt
- Ambiorix signal/slot<br>
https://gitlab.com/prpl-foundation/components/ambiorix/libraries/libamxp/-/blob/main/doc/signal_slot.md