// Fill this in (see docs/STORE-LAUNCH.th.md, step B). Empty values = offline mode,
// the game then plays exactly like the single-player web version.
// Firebase web config is public by design: security comes from firestore.rules and Cloud Functions.
window.BEETLE_CONFIG = {
  firebase: {
    apiKey: "",
    authDomain: "",
    projectId: "",
    storageBucket: "",
    messagingSenderId: "",
    appId: ""
  },
  functionsRegion: "asia-southeast1",
  emulator: false, // true = use local Firebase emulators (developers only)
  // RevenueCat public SDK keys (Project settings > API keys). Leave empty to hide the gem shop.
  revenuecat: { android: "", ios: "" }
};
