const { onRequest } = require("firebase-functions/v2/https");
const admin = require("firebase-admin");

admin.initializeApp();
const db = admin.database();

exports.authDevice = onRequest({ cors: true }, async (req, res) => {
  if (req.method !== "POST") {
    res.status(405).json({ error: "Method not allowed" });
    return;
  }

  const { deviceToken } = req.body;
  if (!deviceToken) {
    res.status(400).json({ error: "Missing deviceToken" });
    return;
  }

  const snap = await db.ref("device_tokens/" + deviceToken).once("value");
  const tokenData = snap.val();

  if (!tokenData || !tokenData.active) {
    res.status(403).json({ error: "Invalid or inactive device token" });
    return;
  }

  const deviceId = tokenData.deviceId;

  await db.ref("devices/" + deviceId + "/info").update({
    lastAuthAt: admin.database.ServerValue.TIMESTAMP,
    ip: req.ip,
  });

  const customToken = await admin.auth().createCustomToken("device_" + deviceId, {
    deviceId: deviceId,
    isDevice: true,
  });

  res.json({ token: customToken, deviceId: deviceId });
});
