const admin = require("firebase-admin");

// Mock firebase-admin before requiring the function
jest.mock("firebase-admin", () => {
  const dbData = {};
  const refCache = {};
  const mockRef = (path) => {
    if (!refCache[path]) {
      refCache[path] = {
        once: jest.fn().mockImplementation(async () => ({
          val: () => {
            const parts = path.split("/");
            let node = dbData;
            for (const p of parts) {
              if (!node || typeof node !== "object") return null;
              node = node[p];
            }
            return node || null;
          },
        })),
        update: jest.fn().mockResolvedValue(undefined),
      };
    }
    return refCache[path];
  };

  const mockAuth = {
    createCustomToken: jest
      .fn()
      .mockImplementation(async (uid) => `custom-token-for-${uid}`),
  };

  return {
    initializeApp: jest.fn(),
    database: Object.assign(
      jest.fn(() => ({
        ref: mockRef,
      })),
      { ServerValue: { TIMESTAMP: "SERVER_TIMESTAMP" } }
    ),
    auth: jest.fn(() => mockAuth),
    _dbData: dbData,
    _refCache: refCache,
    _mockAuth: mockAuth,
  };
});

// Mock firebase-functions/v2/https
jest.mock("firebase-functions/v2/https", () => ({
  onRequest: (opts, handler) => handler,
}));

const { authDevice } = require("./index");

function mockReq(method, body = {}) {
  return { method, body, ip: "192.168.1.100" };
}

function mockRes() {
  const res = {
    statusCode: 200,
    body: null,
    status: jest.fn(function (code) {
      this.statusCode = code;
      return this;
    }),
    json: jest.fn(function (data) {
      this.body = data;
      return this;
    }),
  };
  return res;
}

function seedToken(token, data) {
  if (!admin._dbData.device_tokens) admin._dbData.device_tokens = {};
  admin._dbData.device_tokens[token] = data;
}

beforeEach(() => {
  for (const key of Object.keys(admin._dbData)) delete admin._dbData[key];
  for (const key of Object.keys(admin._refCache)) delete admin._refCache[key];
  jest.clearAllMocks();
});

describe("authDevice", () => {
  test("rejects non-POST methods", async () => {
    const req = mockReq("GET");
    const res = mockRes();
    await authDevice(req, res);
    expect(res.status).toHaveBeenCalledWith(405);
    expect(res.body.error).toBe("Method not allowed");
  });

  test("returns 400 when deviceToken is missing", async () => {
    const req = mockReq("POST", {});
    const res = mockRes();
    await authDevice(req, res);
    expect(res.status).toHaveBeenCalledWith(400);
    expect(res.body.error).toBe("Missing deviceToken");
  });

  test("returns 403 for invalid token", async () => {
    const req = mockReq("POST", { deviceToken: "nonexistent" });
    const res = mockRes();
    await authDevice(req, res);
    expect(res.status).toHaveBeenCalledWith(403);
    expect(res.body.error).toMatch(/Invalid/);
  });

  test("returns 403 for inactive token", async () => {
    seedToken("test-token", {
      deviceId: "inverter-1",
      name: "Test",
      active: false,
    });
    const req = mockReq("POST", { deviceToken: "test-token" });
    const res = mockRes();
    await authDevice(req, res);
    expect(res.status).toHaveBeenCalledWith(403);
  });

  test("returns custom token for valid active token", async () => {
    seedToken("valid-token", {
      deviceId: "inverter-roof",
      name: "Roof",
      active: true,
    });
    const req = mockReq("POST", { deviceToken: "valid-token" });
    const res = mockRes();
    await authDevice(req, res);
    expect(res.json).toHaveBeenCalled();
    expect(res.body.token).toBe("custom-token-for-device_inverter-roof");
    expect(res.body.deviceId).toBe("inverter-roof");
  });

  test("creates custom token with correct UID format", async () => {
    seedToken("tok1", {
      deviceId: "my-device",
      name: "D",
      active: true,
    });
    const req = mockReq("POST", { deviceToken: "tok1" });
    const res = mockRes();
    await authDevice(req, res);
    expect(admin._mockAuth.createCustomToken).toHaveBeenCalledWith(
      "device_my-device",
      expect.objectContaining({ deviceId: "my-device", isDevice: true })
    );
  });

  test("updates device info with IP and timestamp", async () => {
    seedToken("tok2", {
      deviceId: "inv-2",
      name: "Inv",
      active: true,
    });
    const req = mockReq("POST", { deviceToken: "tok2" });
    const res = mockRes();
    await authDevice(req, res);
    const db = admin.database();
    const ref = db.ref("devices/inv-2/info");
    expect(ref.update).toHaveBeenCalledWith(
      expect.objectContaining({ ip: "192.168.1.100" })
    );
  });
});
