/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* DABKE's mix out, sample by sample (dabke.c post_chain's loop as 0.26 had it, moved here word for word): from the
 * mix's lines through the ensemble, the tracks' own CHORUS, the CHORUS pedal, the DRIVE, the delay and the reverb, the
 * PA, the tape, the BRIGHTNESS and the MASTER EQ to the output. (0.27) Included twice by post_chain, no guard:
 * MV_PAN 0, as 0.26 had it (every track's PAN at the centre: the same code, the same sound to the bit), and MV_PAN 1 while
 * a PAN is at work (dabke.h MOVE): the side lines of the tracks' dry sound (gm[7]: the lead's, the drone's and the left
 * hand's, before the pedals; gm[8]: the bass's and the drums', after the effects, where they join), left = middle +
 * side, right = middle - side; the spread sounds' balance (the left hand's ensemble bE, the tracks' own CHORUS lines bP
 * and bB: left times 1 + b, right times 1 - b), each along a line through the block */
    for (i = 0; i < n; i++) {
        float pre = gm[0][i], low = gm[1][i], post = gm[2][i], send = gm[3][i], rsend = gm[4][i];
        float eL, eR, oL, oR, ew = 0.0f, wet = 0.0f, wetR = 0.0f, xL, xR, m, cBL = 0.0f, cBR = 0.0f;
        /* the left hand's sound through three swept taps: an ensemble */
        ensBuf[ensW] = low;
        ensPh += 0.6f / SR; WRAP(ensPh);
        ensPh2 += 5.3f / SR; WRAP(ensPh2);
        if (ensOn) {
            eL = tap(ensBuf, ensW, 1023u, (0.006f + 0.0028f * sin_turn(ensPh) + 0.0003f * sin_turn(ensPh2)) * SR);
            eR = tap(ensBuf, ensW, 1023u, (0.006f + 0.0028f * sin_turn(fracf(ensPh + 0.5f)) + 0.0003f * sin_turn(fracf(ensPh2 + 0.5f))) * SR);
        } else eL = eR = low;
#if MV_PAN
        eL *= 1.0f + bE;                /* (0.27: the ensemble's balance, its tracks' PAN) */
        eR *= 1.0f - bE;
#endif
        ensW = (ensW + 1u) & 1023u;
        oL = pre + low * 0.5f + eL * 0.6f;
        oR = pre + low * 0.5f + eR * 0.6f;
#if MV_PAN
        oL += gm[7][i];                 /* (0.27: the lead's, the drone's and the left hand's side line: their PAN) */
        oR -= gm[7][i];
#endif
        if (choRunP || choRunB) {       /* the tracks' own chorus: two swept taps each, left and right opposite (the lead's,
                                         * the drone's and the left hand's into the pedals with the rest; a bass sound's
                                         * beside it, below) */
            float dl, dr;
            choPh += 0.5f / SR; WRAP(choPh);
            dl = (0.014f + 0.0045f * sin_turn(choPh)) * SR;
            dr = (0.014f + 0.0045f * sin_turn(fracf(choPh + 0.5f))) * SR;
            if (choRunP) {
                choBufP[choW] = gm[5][i];
#if MV_PAN
                oL += tap(choBufP, choW, 1023u, dl) * 0.85f * (1.0f + bP);   /* (0.27: its balance) */
                oR += tap(choBufP, choW, 1023u, dr) * 0.85f * (1.0f - bP);
#else
                oL += tap(choBufP, choW, 1023u, dl) * 0.85f;
                oR += tap(choBufP, choW, 1023u, dr) * 0.85f;
#endif
            }
            if (choRunB) {
                choBufB[choW] = gm[6][i];
#if MV_PAN
                cBL = tap(choBufB, choW, 1023u, dl) * 0.85f * (1.0f + bB);   /* (0.27: its balance) */
                cBR = tap(choBufB, choW, 1023u, dr) * 0.85f * (1.0f - bB);
#else
                cBL = tap(choBufB, choW, 1023u, dl) * 0.85f;
                cBR = tap(choBufB, choW, 1023u, dr) * 0.85f;
#endif
            }
            choW = (choW + 1u) & 1023u;
        }
        chBuf[chW] = (oL + oR) * 0.5f;
        if (chorusOn) {
            float c = par[P_CHORUS];
            chPh += 0.45f / SR; WRAP(chPh);
            oL = oL * (1.0f - 0.25f * c) + tap(chBuf, chW, 1023u, (0.012f + 0.004f * sin_turn(chPh)) * SR) * c * 0.85f;
            oR = oR * (1.0f - 0.25f * c) + tap(chBuf, chW, 1023u, (0.012f + 0.004f * sin_turn(fracf(chPh + 0.5f))) * SR) * c * 0.85f;
        }
        chW = (chW + 1u) & 1023u;
        if (driveOn) { oL = clip3(oL * K.dg2) * K.dn2; oR = clip3(oR * K.dg2) * K.dn2; }
        if (echoOn) {               /* the echo; changing its time bends the pitch of what is in it, as a tape's */
            float erp, rd;
            uint32_t eri;
            echoD += (K.echoTarget - echoD) * 0.0004f;
            erp = (float)echoW - echoD; if (erp < 0.0f) erp += (float)ECHO_N;
            if (erp >= (float)ECHO_N) erp = 0.0f;
            eri = (uint32_t)erp;
            rd = ((float)echoBuf[eri] + ((float)echoBuf[eri + 1u >= ECHO_N ? 0u : eri + 1u] - (float)echoBuf[eri]) * (erp - (float)eri)) * (1.0f / 16384.0f);
            echoLp += (rd - echoLp) * 0.35f + DN;
            echoBuf[echoW] = (int16_t)clampf((send + echoLp * par[P_ECHOFB]) * 16384.0f, -32767.0f, 32767.0f);
            if (++echoW >= ECHO_N) echoW = 0;
            ew = rd * par[P_ECHO];
            oL += ew; oR += ew;
        }
        if (revOn) {                /* RAGA MEOW's reverb (0.23): its ROOM, HALL or TEMPLE, its SIZE, DAMP and PRE */
            float rl, rr, g = par[P_REVERB] * par[P_REVERB] * RV_OUT;   /* (its MIX on a curve: 100 is RAGA MEOW's
                                         * return, 60 about the old reverb's level, so a song from before keeps its
                                         * balance) */
            reverb_half(rsend + ew, &rl, &rr);
            wet = rl * g;
            wetR = rr * g;
        }
        xL = oL + wet + post + cBL; xR = oR + wetR + post + cBR;
#if MV_PAN
        xL += gm[8][i];                 /* (0.27: the bass's and the drums' side line: their PAN) */
        xR -= gm[8][i];
#endif
        if (paOn) {                 /* the wedding's PA: no lows, a horn's honk, pushed into its limit, the hall's slap */
            float x = (xL + xR) * 0.5f, h, sl;
            paH += (x - paH) * paHk; x -= paH;
            paL += paF * paB; h = x - paL - 0.7f * paB; paB += paF * h + DN;
            {                       /* driven into its limit, then back down: as loud as before, but pushed and honking */
                float g = 1.0f + 6.0f * pa;
                x = clip3((x + paB * 1.3f * pa) * g) * (1.15f / g);
            }
            paLp += (x - paLp) * paLk + DN;
            sl = (float)slapBuf[slapW] * (1.0f / 16384.0f);
            slapBuf[slapW] = (int16_t)clampf(paLp * 16384.0f, -32767.0f, 32767.0f);
            if (++slapW >= SLAP_N) slapW = 0;
            x = paLp + sl * 0.3f;
            xL = xL * (1.0f - pa) + x * pa; xR = xR * (1.0f - pa) + x * pa;
        }
        if (wowOn) {                /* the cassette it was copied onto */
            float dl;
            wowPh += 0.55f / SR; WRAP(wowPh);
            wowPh2 += 6.3f / SR; WRAP(wowPh2);
            wowL[wowW] = xL; wowR[wowW] = xR;
            dl = (0.006f + par[P_WOW] * (0.0035f * sin_turn(wowPh) + 0.00012f * sin_turn(wowPh2))) * SR;
            xL = tap(wowL, wowW, 1023u, dl); xR = tap(wowR, wowW, 1023u, dl);
            wowW = (wowW + 1u) & 1023u;
        }
        if (ageOn) {
            xL = clip3(xL * K.ageG) * K.ageN; xR = clip3(xR * K.ageG) * K.ageN;
            agL += (xL - agL) * K.ageLp + DN; agR += (xR - agR) * K.ageLp + DN;
            ahL += (agL - ahL) * K.ageHp; ahR += (agR - ahR) * K.ageHp;
            xL = agL - ahL; xR = agR - ahR;
        }
        { float h = (xL + xR) * 0.5f; dq_sum += h * h; }   /* (the save's silence: the sound without the tape's hiss) */
        if (hissAmt != 0.0f) { xL += noise() * hissAmt; xR += noise() * hissAmt; }
        if (brightOn) { xL = bq_run(&fBrL, xL); xR = bq_run(&fBrR, xR); }
        if (eqOn) {                 /* the MASTER EQ, the last on the whole sound (after every effect, before the limit):
                                     * a mixer's three, a low shelf at 250 Hz, a wide bell at 1 kHz, a high shelf at
                                     * 3.5 kHz (RAGA MEOW's); a flat band left out */
            if (eqOn & 1u) { xL = bq_run(&eqf[0], xL); xR = bq_run(&eqf[3], xR); }
            if (eqOn & 2u) { xL = bq_run(&eqf[1], xL); xR = bq_run(&eqf[4], xR); }
            if (eqOn & 4u) { xL = bq_run(&eqf[2], xL); xR = bq_run(&eqf[5], xR); }
        }
        xL = clip3(xL * 0.75f); xR = clip3(xR * 0.75f);
        m = (xL + xR) * 0.5f;
        sq_sum += m * m;
        if ((scopeDiv++ & 3u) == 0u) { scopeRing[scopeW] = (int16_t)(m * 32767.0f); scopeW = (scopeW + 1u) % DAB_SCOPE; }
        mg += dmg;
        if (mg != 1.0f) { xL *= mg; xR *= mg; }
        lr[2 * i] = (int32_t)(xL * gain);
        lr[2 * i + 1] = (int32_t)(xR * gain);
#if MV_PAN
        bE += dbE;
        bP += dbP;
        bB += dbB;
#endif
    }
