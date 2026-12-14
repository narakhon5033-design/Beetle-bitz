// Beetle Bitz server: the parts of the game that must not be trusted to the phone.
//
//  gachaPull     premium (paid-gem) capsule machine, cosmetics only, server RNG + pity
//  marketClaim   market trades: open only during raid hours (12:00/17:00/21:00 Thai time,
//                1 hour each), max 3 trades per player per day, one buyer per offer
//  raidHit       raid boss hits: max 3 hits, max 8 players, capped damage per hit
//  revenuecat    webhook from RevenueCat: credits gems after a real store purchase,
//                takes them back on refund
//  reportPlayer  chat report; several reports from different players mute the player
//  deleteAccount store-required "delete my account and data"
const { onCall, onRequest, HttpsError } = require('firebase-functions/v2/https');
const { setGlobalOptions } = require('firebase-functions/v2');
const { defineSecret } = require('firebase-functions/params');
const { initializeApp } = require('firebase-admin/app');
const { getFirestore, FieldValue } = require('firebase-admin/firestore');
const { getAuth } = require('firebase-admin/auth');
const crypto = require('node:crypto');
const C = require('./catalog');
const { rollPremium, validRid, checkRaidHit } = require('./rules');

initializeApp();
const db = getFirestore();
setGlobalOptions({ region: 'asia-southeast1', maxInstances: 10 });

const RC_WEBHOOK_AUTH = defineSecret('REVENUECAT_WEBHOOK_AUTH');
const needUser = req => {
  if (!req.auth) throw new HttpsError('unauthenticated', 'sign in first');
  return req.auth.uid;
};
const rng = () => crypto.randomInt(0, 2 ** 32) / 2 ** 32;

/* ---------- premium gacha ---------- */
exports.gachaPull = onCall(async req => {
  const uid = needUser(req);
  const n = req.data && Number(req.data.n) === 10 ? 10 : 1;
  const cost = C.PREMIUM_COST[n];
  const wref = db.doc(`wallets/${uid}`);
  return db.runTransaction(async tx => {
    const w = (await tx.get(wref)).data() || {};
    const gems = w.gems || 0;
    if (gems < cost) throw new HttpsError('failed-precondition', `need ${cost} gems`);
    const { items, pity, pitySSR } = rollPremium(n, w.pity || 0, w.pitySSR || 0, rng);
    tx.set(wref, { gems: gems - cost, pity, pitySSR, spent: (w.spent || 0) + cost }, { merge: true });
    // Items wait in the inbox until the game has added them to the save (see bridge.js).
    const ids = items.map(it => {
      const ref = db.collection(`inbox/${uid}/items`).doc();
      tx.set(ref, { ...it, src: 'gacha', at: FieldValue.serverTimestamp() });
      return ref.id;
    });
    tx.create(db.collection('gacha_log').doc(), { uid, n, cost, items, t: FieldValue.serverTimestamp() });
    return { items: items.map((it, i) => ({ ...it, id: ids[i] })), gems: gems - cost };
  });
});

/* ---------- market ---------- */
exports.marketClaim = onCall(async req => {
  const uid = needUser(req);
  const d = req.data || {};
  const offerId = String(d.offerId || '');
  if (!/^[a-z0-9]{6,30}$/.test(offerId)) throw new HttpsError('invalid-argument', 'bad offer id');
  const claimRef = db.doc(`claims/${offerId}`);

  if (d.cancel) {
    if (d.seller !== uid) throw new HttpsError('permission-denied', 'only the seller can cancel');
    await claimRef.create({ seller: uid, cancel: true, t: Date.now() }).catch(() => {
      throw new HttpsError('already-exists', 'offer already taken');
    });
    return { ok: true };
  }

  if (d.buyer !== uid) throw new HttpsError('permission-denied', 'buyer must be you');
  const seller = String(d.seller || '');
  if (!seller || seller === uid) throw new HttpsError('invalid-argument', 'bad seller');
  if (!C.windowOpen()) throw new HttpsError('failed-precondition', 'market closed');
  const { date } = C.thaiNow();
  const dayRef = db.doc(`market_daily/${uid}_${date}`);
  return db.runTransaction(async tx => {
    const [claim, day, shop] = await Promise.all([tx.get(claimRef), tx.get(dayRef), tx.get(db.doc(`market/${seller}`))]);
    if (claim.exists) throw new HttpsError('already-exists', 'offer already taken');
    const offers = (shop.data() || {}).offers || [];
    if (!offers.some(o => o && o.id === offerId)) throw new HttpsError('not-found', 'offer gone');
    const used = (day.data() || {}).n || 0;
    if (used >= C.MARKET_TRADES_PER_DAY) throw new HttpsError('resource-exhausted', 'daily trade limit');
    tx.create(claimRef, { buyer: uid, seller, t: Date.now() });
    tx.set(dayRef, { n: used + 1, uid, date }, { merge: true });
    return { ok: true, left: C.MARKET_TRADES_PER_DAY - used - 1 };
  });
});

/* ---------- raid ---------- */
exports.raidHit = onCall(async req => {
  const uid = needUser(req);
  const d = req.data || {};
  const rid = String(d.rid || '');
  if (!validRid(rid)) throw new HttpsError('failed-precondition', 'no raid right now');
  const hitsCol = db.collection(`raids/${rid}/hits`);
  const ref = hitsCol.doc(uid);
  return db.runTransaction(async tx => {
    const [mine, all] = await Promise.all([tx.get(ref), tx.get(hitsCol)]);
    if (!mine.exists && all.size >= C.RAID_MAX_PLAYERS) throw new HttpsError('resource-exhausted', 'raid room full');
    const err = checkRaidHit(mine.data() || null, d);
    if (err) throw new HttpsError('invalid-argument', err);
    tx.set(ref, { nick: String(d.nick || '').slice(0, 20), dmg: Math.round(d.dmg), n: d.n, t: Date.now() });
    return { ok: true };
  });
});

/* ---------- RevenueCat webhook ---------- */
// RevenueCat dashboard > Integrations > Webhooks: URL = this function, Authorization = the secret.
exports.revenuecat = onRequest({ secrets: [RC_WEBHOOK_AUTH] }, async (req, res) => {
  const expected = Buffer.from(RC_WEBHOOK_AUTH.value());
  const got = Buffer.from(String(req.get('authorization') || ''));
  if (got.length !== expected.length || !crypto.timingSafeEqual(got, expected)) return res.status(401).send('no');
  const ev = (req.body && req.body.event) || {};
  const gems = C.GEM_PACKS[ev.product_id];
  const uid = ev.app_user_id;
  const credit = ['INITIAL_PURCHASE', 'NON_RENEWING_PURCHASE'].includes(ev.type);
  const refund = ev.type === 'CANCELLATION' && ev.cancel_reason === 'CUSTOMER_SUPPORT';
  if (!ev.id || !gems || !uid || uid.startsWith('$RCAnonymousID') || !(credit || refund)) return res.status(200).send('ignored');
  const evRef = db.doc(`iap_events/${ev.id}`);
  await db.runTransaction(async tx => {
    if ((await tx.get(evRef)).exists) return; // RevenueCat retries; credit once
    const delta = credit ? gems : -gems;
    tx.set(evRef, { uid, type: ev.type, product: ev.product_id, store: ev.store || '', delta, env: ev.environment || '', t: FieldValue.serverTimestamp() });
    tx.set(db.doc(`wallets/${uid}`), { gems: FieldValue.increment(delta), bought: FieldValue.increment(credit ? gems : 0) }, { merge: true });
  });
  res.status(200).send('ok');
});

/* ---------- chat reports ---------- */
exports.reportPlayer = onCall(async req => {
  const uid = needUser(req);
  const d = req.data || {};
  const target = String(d.target || '');
  if (!/^[A-Za-z0-9_-]{6,128}$/.test(target) || target === uid) throw new HttpsError('invalid-argument', 'bad player');
  const reason = ['abuse', 'spam', 'sexual', 'cheat', 'other'].includes(d.reason) ? d.reason : 'other';
  const now = Date.now();
  // One report per reporter per target; a new report replaces the old one.
  await db.doc(`reports/${target}_${uid}`).set({
    target, reporter: uid, reason, text: String(d.text || '').slice(0, 300), nick: String(d.nick || '').slice(0, 20), t: now
  });
  const recent = await db.collection('reports').where('target', '==', target).where('t', '>', now - C.REPORT_WINDOW_MS).get();
  if (recent.size >= C.REPORTS_TO_MUTE) {
    await db.doc(`moderation/${target}`).set({ until: now + C.MUTE_MS, reports: recent.size, t: now }, { merge: true });
    await db.doc(`chat/${target}`).delete();
    return { ok: true, muted: true };
  }
  return { ok: true, muted: false };
});

/* ---------- account deletion (Google Play + App Store requirement) ---------- */
exports.deleteAccount = onCall(async req => {
  const uid = needUser(req);
  const docs = ['saves', 'players', 'chat', 'gifts', 'market', 'wallets', 'blocks'].map(c => db.doc(`${c}/${uid}`));
  await db.recursiveDelete(db.doc(`inbox/${uid}`));
  const batch = db.batch();
  docs.forEach(r => batch.delete(r));
  await batch.commit();
  await getAuth().deleteUser(uid);
  return { ok: true };
});
