// Node-RED settings for the gauge server. Anything not set here uses
// Node-RED's defaults. Secrets come from the environment (see ../.env).
const adminHash = process.env.NODE_RED_ADMIN_HASH;

module.exports = {
  uiPort: 1880,
  flowFile: "flows.json",
  flowFilePretty: true,
  credentialSecret: process.env.NODE_RED_CREDENTIAL_SECRET,

  // Editor login, enabled when scripts/setup.sh has stored a password hash.
  adminAuth: adminHash
    ? {
        type: "credentials",
        users: [
          {
            username: process.env.NODE_RED_ADMIN_USER || "admin",
            password: adminHash,
            permissions: "*",
          },
        ],
      }
    : undefined,

  logging: {
    console: { level: "info", metrics: false, audit: false },
  },

  functionExternalModules: false,
  exportGlobalContextKeys: false,
  editorTheme: {
    projects: { enabled: false },
    tours: false,
  },
};
