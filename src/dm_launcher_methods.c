/****************************************************************************
**
** Copyright (c) 2020 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "launcher.h"
#include "dm_launcher.h"

static int launcher_build_cmd(amxc_array_t* cmd, amxc_var_t* settings) {
    amxc_var_for_each(p, settings) {
        amxc_array_append_data(cmd, strdup(GET_CHAR(p, NULL)));
        amxc_var_delete(&p);
    }

    return 0;
}

 static void launcher_read_stdout(int fd, void* priv) {
    char buffer[1024] = "";
    amxd_object_t* object = (amxd_object_t*)priv;
    uint32_t pid = amxd_object_get_value(uint32_t, object, "PID", NULL);
    while(read(fd, buffer, 1023) > 0) {
        printf("[%d] - %s", pid, buffer);
    }
 }

amxd_status_t _start(amxd_object_t* object,
                     UNUSED amxd_function_t* func,
                     UNUSED amxc_var_t* args,
                     UNUSED amxc_var_t* ret) {
    int retval = 0;
    amxp_proc_ctrl_t* proc_ctrl = object->priv;
    char* status = amxd_object_get_value(cstring_t, object, "Status", NULL);
    amxd_param_t* cmd = amxd_object_get_param_def(object, "Command");
    amxc_var_t settings;
    amxc_var_init(&settings);

    if (proc_ctrl == NULL) {
        int fd = -1;
        amxo_parser_t* parser = launcher_get_parser();
        retval = amxp_proc_ctrl_new(&proc_ctrl, launcher_build_cmd);
        when_failed(retval, exit);
        fd = amxp_subproc_open_fd(proc_ctrl->proc, STDOUT_FILENO);
        amxo_connection_add(parser, fd, launcher_read_stdout, NULL, AMXO_CUSTOM, object);
        object->priv = proc_ctrl;
    }

    if((status == NULL) || (strcmp(status, "Running") != 0)) {
        amxc_var_convert(&settings, &cmd->value, AMXC_VAR_ID_LIST);
        retval = amxp_proc_ctrl_start(proc_ctrl, 0, &settings);
        if(retval == 0) {
            retval = launcher_update_status(object, "Running");
        } else {
            launcher_update_status(object, "Error");
        }
    }

exit:
    free(status);

    return (retval == 0)?amxd_status_ok:amxd_status_unknown_error;
}

amxd_status_t _stop(amxd_object_t* object,
                     UNUSED amxd_function_t* func,
                     UNUSED amxc_var_t* args,
                     UNUSED amxc_var_t* ret) {
    int retval = 0;
    amxp_proc_ctrl_t* proc_ctrl = object->priv;
    char* status = amxd_object_get_value(cstring_t, object, "Status", NULL);

    when_null(proc_ctrl, exit);

    if((status != NULL) || (strcmp(status, "Running") == 0)) {
        retval = amxp_proc_ctrl_stop(proc_ctrl);
    }

exit:
    return (retval == 0)?amxd_status_ok:amxd_status_unknown_error;
}