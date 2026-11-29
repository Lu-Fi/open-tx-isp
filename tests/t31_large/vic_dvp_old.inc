/* verbatim from origin/next tx_isp_vic_start (before the de-lift), wrapped as a function */
static int old_dvp_input_fmt(const struct tx_isp_dvp_bus *dvp, unsigned mbus_code, unsigned *out)
{
    unsigned vic_input_fmt = 0;
        /* OEM exact mbus_code → VIC input format switch.
         * Determines the DVP data format bits for VIC register 0x10. */
        if (mbus_code >= 0x3010) {
            if (mbus_code >= 0x3200 && mbus_code < 0x3210) {
                /* RGBIR 10-bit native */
                goto dvp_10bit_native;
            } else if (mbus_code >= 0x3300 && mbus_code < 0x3310) {
                /* RGBIR 12-bit → special format */
                goto dvp_special;
            } else if (mbus_code >= 0x3100 && mbus_code < 0x3110) {
                /* RGBIR 8-bit → 8-bit interleaved */
                goto dvp_8bit_interleaved;
            } else if (mbus_code >= 0x3013 && mbus_code < 0x3015) {
                /* DPCM8 Bayer → 8-bit interleaved */
                goto dvp_8bit_interleaved;
            } else if (mbus_code >= 0x3010 && mbus_code < 0x3013) {
                /* 12-bit Bayer → special format */
                goto dvp_special;
            } else if (mbus_code >= 0x3110) {
                goto dvp_fmt_unsupported;
            }
        } else if (mbus_code >= 0x300e && mbus_code < 0x3010) {
            /* 10-bit Bayer GBRG/RGGB (0x300e, 0x300f) */
            goto dvp_10bit_native;
        } else if (mbus_code == 0x300a) {
            /* 10-bit SGRBG */
            goto dvp_10bit_native;
        } else if (mbus_code == 0x3008) {
            /* 10-bit SGBRG → special format */
            goto dvp_special;
        } else if (mbus_code == 0x3007) {
            /* 10-bit SBGGR */
            goto dvp_10bit_native;
        } else if (mbus_code >= 0x3001 && mbus_code < 0x3003) {
            /* 8-bit Bayer interleaved (2x8) */
            vic_input_fmt = 0xc0000;
            goto dvp_8bit_interleaved;
        } else if (mbus_code == 0x2011 ||
                   (mbus_code >= 0x2002 && mbus_code < 0x2006)) {
            vic_input_fmt = 0xc0000;
        } else if (mbus_code == 0x1008) {
            vic_input_fmt = 0x80000;
        } else if (mbus_code == 0x1006) {
            vic_input_fmt = 0xa0000;
        } else {
            goto dvp_fmt_unsupported;
        }
        goto dvp_apply;

dvp_10bit_native:
        if (dvp->mode != SENSOR_DVP_SONY_MODE) {
            if (dvp->gpio == DVP_PA_LOW_10BIT) {
                vic_input_fmt = 0x20000;
            } else if (dvp->gpio == DVP_PA_HIGH_10BIT) {
                vic_input_fmt = 0x120000;
            } else {
                pr_err("%s[%d] VIC failed to config DVP mode!(10bits-sensor)\n",
                       __func__, __LINE__);
                return -1;
            }
        } else {
            if (dvp->gpio == DVP_PA_LOW_10BIT) {
                vic_input_fmt = 0x30000;
            } else if (dvp->gpio == DVP_PA_HIGH_10BIT) {
                vic_input_fmt = 0x130000;
            } else {
                pr_err("%s[%d] VIC failed to config DVP SONY mode!(10bits-sensor)\n",
                       __func__, __LINE__);
                return -1;
            }
        }
        goto dvp_apply;

dvp_8bit_interleaved:
        /* vic_input_fmt keeps value from entry (0xc0000 for Bayer8, 0 for RGBIR8) */
        if (dvp->gpio == DVP_PA_HIGH_8BIT)
            vic_input_fmt = 0x100000;
        else if (dvp->gpio != DVP_PA_LOW_8BIT) {
            pr_err("%s[%d] VIC failed to config DVP mode!(8bits-sensor)\n",
                   __func__, __LINE__);
            return -1;
        }
        goto dvp_apply;

dvp_special:
        vic_input_fmt = 0x40000;
        if (dvp->mode == SENSOR_DVP_SONY_MODE)
            vic_input_fmt = 0x50000;
        goto dvp_apply;

dvp_fmt_unsupported:
        pr_err("%s[%d] VIC do not support this format 0x%x\n",
               __func__, __LINE__, mbus_code);
        return -1;

dvp_apply:
    *out = vic_input_fmt;
    return 0;
}
