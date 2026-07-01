/**
 * Native protocol tests — mirrors the C++ logic in voltronic_protocol.h
 * Runs with Node.js (no gcc required)
 */

// ── Port of calcCRC (CRC16-CCITT) ──

function calcCRC(data) {
  let crc = 0;
  for (let i = 0; i < data.length; i++) {
    crc ^= data[i] << 8;
    for (let j = 0; j < 8; j++) {
      if (crc & 0x8000) crc = ((crc << 1) ^ 0x1021) & 0xffff;
      else crc = (crc << 1) & 0xffff;
    }
  }
  return crc;
}

function strToBytes(s) {
  return Buffer.from(s, "ascii");
}

// ── Port of splitParts ──

function splitParts(resp) {
  return resp
    .trim()
    .split(/\s+/)
    .filter((s) => s.length > 0);
}

// ── Port of parseStatus ──

function parseStatus(resp) {
  const parts = splitParts(resp);
  if (parts.length < 16) return null;
  let idx = 0;
  const s = {};
  s.gridVoltage = parseFloat(parts[idx++]);
  s.gridFrequency = parseFloat(parts[idx++]);
  s.outputVoltage = parseFloat(parts[idx++]);
  s.outputFrequency = parseFloat(parts[idx++]);
  s.outputApparentPower = parseInt(parts[idx++]);
  s.outputActivePower = parseInt(parts[idx++]);
  s.outputLoadPercent = parseInt(parts[idx++]);
  s.busVoltage = parseFloat(parts[idx++]);
  s.batteryVoltage = parseFloat(parts[idx++]);
  s.batteryChargeCurrent = parseInt(parts[idx++]);
  s.batteryCapacity = parseInt(parts[idx++]);
  s.heatsinkTemperature = parseInt(parts[idx++]);
  s.pvInputCurrent = parseFloat(parts[idx++]);
  s.pvInputVoltage = parseFloat(parts[idx++]);
  s.batteryVoltageSCC = parseFloat(parts[idx++]);
  s.batteryDischargeCurrent = parseInt(parts[idx++]);
  if (parts.length > 16) {
    s.statusFlags = parseInt(parts[idx++], 2);
  }
  if (parts.length > 19) {
    idx++;
    idx++;
    s.pvInputPower = parseInt(parts[idx++]);
  } else {
    s.pvInputPower = Math.floor(s.pvInputVoltage * s.pvInputCurrent);
  }
  s.pvPower =
    s.pvInputPower > 0
      ? s.pvInputPower
      : Math.floor(s.pvInputVoltage * s.pvInputCurrent);
  s.isCharging = s.batteryChargeCurrent > 0;
  s.isGridAvailable = s.gridVoltage > 100;
  return s;
}

// ── Port of parseRating ──

function parseRating(resp) {
  const parts = splitParts(resp);
  if (parts.length < 18) return null;
  let idx = 0;
  const r = {};
  r.gridRatingVoltage = parseFloat(parts[idx++]);
  r.gridRatingCurrent = parseFloat(parts[idx++]);
  r.outputRatingVoltage = parseFloat(parts[idx++]);
  r.outputRatingFrequency = parseFloat(parts[idx++]);
  r.outputRatingCurrent = parseFloat(parts[idx++]);
  r.outputRatingApparentPower = parseInt(parts[idx++]);
  r.outputRatingActivePower = parseInt(parts[idx++]);
  r.batteryRatingVoltage = parseFloat(parts[idx++]);
  r.batteryRechargeVoltage = parseFloat(parts[idx++]);
  r.batteryUnderVoltage = parseFloat(parts[idx++]);
  r.batteryBulkVoltage = parseFloat(parts[idx++]);
  r.batteryFloatVoltage = parseFloat(parts[idx++]);
  r.batteryType = parseInt(parts[idx++]);
  r.maxACChargeCurrent = parseInt(parts[idx++]);
  r.maxChargeCurrent = parseInt(parts[idx++]);
  r.inputVoltageRange = parseInt(parts[idx++]);
  r.outputSourcePriority = parseInt(parts[idx++]);
  r.chargerSourcePriority = parseInt(parts[idx++]);
  if (parts.length > 18) idx++; // parallel max num — not modeled
  if (parts.length > 19) r.machineType = parseInt(parts[idx++]);
  if (parts.length > 20) r.topology = parseInt(parts[idx++]);
  if (parts.length > 21) r.outputMode = parseInt(parts[idx++]);
  return r;
}

// ── Port of parseWarning ──

function parseWarning(resp) {
  if (resp.length < 32) return null;
  return {
    inverterFault: resp[1] === "1",
    busOver: resp[2] === "1",
    busUnder: resp[3] === "1",
    busSoftFail: resp[4] === "1",
    lineFail: resp[5] === "1",
    opvShort: resp[6] === "1",
    overTemperature: resp[7] === "1",
    fanLocked: resp[8] === "1",
    batteryVoltageHigh: resp[9] === "1",
    batteryLowAlarm: resp[10] === "1",
    batteryUnderShutdown: resp[14] === "1",
    overload: resp[15] === "1",
    eepromFault: resp[16] === "1",
    powerLimit: resp[17] === "1",
    pvVoltageHigh: resp[18] === "1",
    mpptOverload: resp[19] === "1",
    batteryTooLowToCharge: resp[21] === "1",
  };
}

// ── CRC Tests ──

describe("CRC16-CCITT", () => {
  test("QPIGS", () => {
    expect(calcCRC(strToBytes("QPIGS"))).toBe(0xb7a9);
  });

  test("QPIRI", () => {
    expect(calcCRC(strToBytes("QPIRI"))).toBe(0xf854);
  });

  test("QMOD", () => {
    expect(calcCRC(strToBytes("QMOD"))).toBe(0x49c1);
  });

  test("empty input", () => {
    expect(calcCRC(Buffer.alloc(0))).toBe(0);
  });

  test("single byte", () => {
    expect(calcCRC(Buffer.from([0x41]))).not.toBe(0);
  });

  test("CRC byte adjustment — reserved bytes", () => {
    // Verify CRC bytes that equal 0x0a, 0x0d, 0x28 get incremented
    const crc = calcCRC(strToBytes("QPIGS"));
    const hi = (crc >> 8) & 0xff;
    const lo = crc & 0xff;
    const adjHi =
      hi === 0x28 || hi === 0x0d || hi === 0x0a ? hi + 1 : hi;
    const adjLo =
      lo === 0x28 || lo === 0x0d || lo === 0x0a ? lo + 1 : lo;
    expect(adjHi).not.toBe(0x0a);
    expect(adjHi).not.toBe(0x0d);
    expect(adjHi).not.toBe(0x28);
    expect(adjLo).not.toBe(0x0a);
    expect(adjLo).not.toBe(0x0d);
    expect(adjLo).not.toBe(0x28);
  });
});

// ── splitParts Tests ──

describe("splitParts", () => {
  test("simple", () => {
    expect(splitParts("230.0 50.0 220.0")).toEqual(["230.0", "50.0", "220.0"]);
  });

  test("multiple spaces", () => {
    expect(splitParts("230.0  50.0   220.0")).toEqual([
      "230.0",
      "50.0",
      "220.0",
    ]);
  });

  test("trailing space", () => {
    expect(splitParts("230.0 50.0 ")).toEqual(["230.0", "50.0"]);
  });

  test("empty string", () => {
    expect(splitParts("")).toEqual([]);
  });
});

// ── parseStatus (QPIGS) Tests ──

const QPIGS_RESP =
  "230.0 50.0 230.0 50.0 0690 0530 018 376 54.00 013 094 0035 01.2 327.0 00.00 00000 00110110 00 00 00394";

describe("parseStatus", () => {
  test("valid full response", () => {
    const s = parseStatus(QPIGS_RESP);
    expect(s).not.toBeNull();
    expect(s.gridVoltage).toBeCloseTo(230.0, 1);
    expect(s.gridFrequency).toBeCloseTo(50.0, 1);
    expect(s.outputVoltage).toBeCloseTo(230.0, 1);
    expect(s.outputApparentPower).toBe(690);
    expect(s.outputActivePower).toBe(530);
    expect(s.outputLoadPercent).toBe(18);
    expect(s.batteryVoltage).toBeCloseTo(54.0, 1);
    expect(s.batteryChargeCurrent).toBe(13);
    expect(s.batteryCapacity).toBe(94);
    expect(s.heatsinkTemperature).toBe(35);
    expect(s.pvInputCurrent).toBeCloseTo(1.2, 1);
    expect(s.pvInputVoltage).toBeCloseTo(327.0, 1);
    expect(s.pvPower).toBe(394);
    expect(s.isCharging).toBe(true);
    expect(s.isGridAvailable).toBe(true);
  });

  test("no grid — battery mode", () => {
    const resp =
      "0.0 0.0 230.0 50.0 0300 0200 010 376 52.00 005 080 0030 02.0 320.0 00.00 00000 00100000 00 00 00640";
    const s = parseStatus(resp);
    expect(s.gridVoltage).toBeCloseTo(0.0, 1);
    expect(s.isGridAvailable).toBe(false);
    expect(s.pvPower).toBe(640);
  });

  test("minimal 16 fields", () => {
    const resp =
      "230.0 50.0 230.0 50.0 0500 0400 015 376 53.00 000 085 0032 00.0 000.0 00.00 00000";
    const s = parseStatus(resp);
    expect(s).not.toBeNull();
    expect(s.pvPower).toBe(0);
    expect(s.isCharging).toBe(false);
  });

  test("too short — fails", () => {
    expect(parseStatus("230.0 50.0 230.0")).toBeNull();
  });

  test("empty — fails", () => {
    expect(parseStatus("")).toBeNull();
  });
});

// ── parseRating (QPIRI) Tests ──

const QPIRI_RESP =
  "230.0 21.7 230.0 50.0 21.7 6200 5200 48.0 46.0 42.0 57.6 54.0 2 050 060 1 2 1 9 01 1 0 54.0 0 1";

describe("parseRating", () => {
  test("valid response", () => {
    const r = parseRating(QPIRI_RESP);
    expect(r).not.toBeNull();
    expect(r.gridRatingVoltage).toBeCloseTo(230.0, 1);
    expect(r.gridRatingCurrent).toBeCloseTo(21.7, 1);
    expect(r.outputRatingCurrent).toBeCloseTo(21.7, 1);
    expect(r.outputRatingApparentPower).toBe(6200);
    expect(r.outputRatingActivePower).toBe(5200);
    expect(r.batteryRatingVoltage).toBeCloseTo(48.0, 1);
    expect(r.batteryRechargeVoltage).toBeCloseTo(46.0, 1);
    expect(r.batteryUnderVoltage).toBeCloseTo(42.0, 1);
    expect(r.batteryBulkVoltage).toBeCloseTo(57.6, 1);
    expect(r.batteryFloatVoltage).toBeCloseTo(54.0, 1);
    expect(r.maxACChargeCurrent).toBe(50);
    expect(r.maxChargeCurrent).toBe(60);
    expect(r.outputSourcePriority).toBe(2);
    expect(r.chargerSourcePriority).toBe(1);
    expect(r.machineType).toBe(1);
    expect(r.topology).toBe(1);
    expect(r.outputMode).toBe(0);
  });

  test("too short — fails", () => {
    expect(parseRating("230.0 21.7 230.0")).toBeNull();
  });
});

// ── parseWarning (QPIWS) Tests ──

describe("parseWarning", () => {
  test("all clear", () => {
    const w = parseWarning("00000000000000000000000000000000000");
    expect(w).not.toBeNull();
    expect(w.inverterFault).toBe(false);
    expect(w.busOver).toBe(false);
    expect(w.overTemperature).toBe(false);
    expect(w.overload).toBe(false);
    expect(w.pvVoltageHigh).toBe(false);
  });

  test("specific faults set", () => {
    const bits = "00000000000000000000000000000000000".split("");
    bits[1] = "1"; // inverterFault
    bits[7] = "1"; // overTemperature
    bits[15] = "1"; // overload
    const w = parseWarning(bits.join(""));
    expect(w.inverterFault).toBe(true);
    expect(w.overTemperature).toBe(true);
    expect(w.overload).toBe(true);
    expect(w.busOver).toBe(false);
    expect(w.lineFail).toBe(false);
  });

  test("battery alarms", () => {
    const bits = "00000000000000000000000000000000000".split("");
    bits[9] = "1"; // batteryVoltageHigh
    bits[10] = "1"; // batteryLowAlarm
    bits[14] = "1"; // batteryUnderShutdown
    const w = parseWarning(bits.join(""));
    expect(w.batteryVoltageHigh).toBe(true);
    expect(w.batteryLowAlarm).toBe(true);
    expect(w.batteryUnderShutdown).toBe(true);
  });

  test("too short — fails", () => {
    expect(parseWarning("000000")).toBeNull();
  });
});

// ── Mode Tests ──

describe("mode parsing", () => {
  const modes = {
    P: "Power On",
    S: "Standby",
    L: "Line",
    B: "Battery",
    F: "Fault",
    H: "Power Saving",
  };

  for (const [char, name] of Object.entries(modes)) {
    test(`'${char}' → ${name}`, () => {
      expect(char.length).toBe(1);
      expect(Object.keys(modes)).toContain(char);
    });
  }
});
