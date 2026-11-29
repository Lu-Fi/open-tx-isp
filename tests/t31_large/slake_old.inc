/* verbatim from origin/next ispcore_slake_module (before the de-lift) */
            /* Process CSI first */
            if (csi_sd && csi_sd->ops && csi_sd->ops->internal && csi_sd->ops->internal->slake_module) {
                int ret;
                pr_info("*** ispcore_slake_module: Calling slake_module for CSI subdev ***\n");
                ret = csi_sd->ops->internal->slake_module(csi_sd);
                if (ret == 0) {
                    pr_info("ispcore_slake_module: CSI slake success");
                } else if (ret != -0x203) {
                    isp_printf(2, (unsigned char*)"error handler!!!\n", csi_sd->module.name);
                    goto slake_error;
                }
            }

            /* Process VIC second */
            if (vic_sd && vic_sd->ops && vic_sd->ops->internal && vic_sd->ops->internal->slake_module) {
                int ret;
                pr_info("*** ispcore_slake_module: Calling slake_module for VIC subdev ***\n");
                ret = vic_sd->ops->internal->slake_module(vic_sd);
                if (ret == 0) {
                    pr_info("ispcore_slake_module: VIC slake success");
                } else if (ret != -0x203) {
                    isp_printf(2, (unsigned char*)"error handler!!!\n", vic_sd->module.name);
                    goto slake_error;
                }
            }

            /* Process FS third */
            if (fs_sd && fs_sd->ops && fs_sd->ops->internal && fs_sd->ops->internal->slake_module) {
                int ret;
                pr_info("*** ispcore_slake_module: Calling slake_module for FS subdev ***\n");
                ret = fs_sd->ops->internal->slake_module(fs_sd);
                if (ret == 0) {
                    pr_info("ispcore_slake_module: FS slake success");
                } else if (ret != -0x203) {
                    isp_printf(2, (unsigned char*)"error handler!!!\n", fs_sd->module.name);
                    goto slake_error;
                }
            }

            /* Process Core fourth (Note: Core should NOT have slake_module to avoid recursion) */
            if (core_sd && core_sd->ops && core_sd->ops->internal && core_sd->ops->internal->slake_module) {
                int ret;
                pr_info("*** ispcore_slake_module: Calling slake_module for Core subdev ***\n");
                ret = core_sd->ops->internal->slake_module(core_sd);
                if (ret == 0) {
                    pr_info("ispcore_slake_module: Core slake success");
                } else if (ret != -0x203) {
                    isp_printf(2, (unsigned char*)"error handler!!!\n", core_sd->module.name);
                    goto slake_error;
                }
            }

            /* Process Sensor last */
            if (sensor_sd && sensor_sd->ops && sensor_sd->ops->internal && sensor_sd->ops->internal->slake_module) {
                int ret;
                pr_info("*** ispcore_slake_module: Calling slake_module for Sensor subdev ***\n");
                ret = sensor_sd->ops->internal->slake_module(sensor_sd);
                if (ret == 0) {
                    pr_info("ispcore_slake_module: Sensor slake success");
                } else if (ret != -0x203) {
                    isp_printf(2, (unsigned char*)"error handler!!!\n", sensor_sd->module.name);
                    goto slake_error;
                }
            }

            pr_info("*** ispcore_slake_module: All subdev slake operations completed using helper functions ***\n");
            goto clock_management;

slake_error:
            pr_err("*** ispcore_slake_module: Subdev slake operation failed ***\n");
            /* Continue to clock management even on error */

clock_management:
