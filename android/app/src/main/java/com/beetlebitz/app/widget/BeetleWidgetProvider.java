package com.beetlebitz.app.widget;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.net.Uri;
import android.view.View;
import android.widget.RemoteViews;
import com.beetlebitz.app.MainActivity;
import com.beetlebitz.app.R;
import java.text.DateFormat;
import java.util.Date;
import org.json.JSONArray;
import org.json.JSONObject;

/**
 * Home-screen widget drawn like a 3-button virtual pet handheld.
 *
 * A moves the cursor, B picks, C goes back (or moves the cursor left on the main screen).
 * Moving around the menus happens inside the widget. Picking a care, training or time
 * choice opens the game with a beetlebitz:// link and the game runs its own action, so
 * prices, rules and minigames stay the same as in the game.
 */
public class BeetleWidgetProvider extends AppWidgetProvider {
    static final String ACTION_BTN = "com.beetlebitz.app.widget.BUTTON";

    static final String[] MENU = { "stat", "feed", "mist", "clean", "train", "speed", "tank", "game" };
    static final String[] MENU_TH = { "สถานะ", "ให้อาหาร", "พ่นน้ำ", "ทำความสะอาด", "ฝึกฝน", "ตัวคูณเวลา", "เปลี่ยนตู้", "เปิดเกม" };
    static final int[] ICON_VIEWS = {
        R.id.w_i0, R.id.w_i1, R.id.w_i2, R.id.w_i3, R.id.w_i4, R.id.w_i5, R.id.w_i6, R.id.w_i7
    };
    static final int[][] BAR_VIEWS = {
        { R.id.w_bl0, R.id.w_bp0, R.id.w_bv0 },
        { R.id.w_bl1, R.id.w_bp1, R.id.w_bv1 },
        { R.id.w_bl2, R.id.w_bp2, R.id.w_bv2 }
    };
    static final int INK = 0xFF22301C, LCD = 0xFFA9B98C;

    @Override
    public void onUpdate(Context ctx, AppWidgetManager mgr, int[] ids) {
        RemoteViews v = render(ctx);
        for (int id : ids) mgr.updateAppWidget(id, v);
    }

    @Override
    public void onReceive(Context ctx, Intent intent) {
        super.onReceive(ctx, intent);
        if (ACTION_BTN.equals(intent.getAction())) {
            press(ctx, intent.getStringExtra("b"));
            refreshAll(ctx);
        }
    }

    static void refreshAll(Context ctx) {
        AppWidgetManager mgr = AppWidgetManager.getInstance(ctx);
        int[] ids = mgr.getAppWidgetIds(new ComponentName(ctx, BeetleWidgetProvider.class));
        if (ids == null || ids.length == 0) return;
        RemoteViews v = render(ctx);
        for (int id : ids) mgr.updateAppWidget(id, v);
    }

    /* ---------- state ---------- */

    static JSONObject tank(JSONObject d, int i) {
        JSONArray t = d == null ? null : d.optJSONArray("tanks");
        return t == null || i < 0 || i >= t.length() ? null : t.optJSONObject(i);
    }

    static int tankCount(JSONObject d) {
        JSONArray t = d == null ? null : d.optJSONArray("tanks");
        return t == null || t.length() == 0 ? 6 : t.length();
    }

    /** Choices of a menu: the time speeds, or the care / training choices of this box. */
    static JSONArray opts(JSONObject d, JSONObject t, String key) {
        if (d == null) return new JSONArray();
        if ("speed".equals(key)) {
            JSONArray s = d.optJSONArray("speeds");
            return s == null ? new JSONArray() : s;
        }
        JSONObject acts = t == null ? null : t.optJSONObject("acts");
        JSONArray a = acts == null ? null : acts.optJSONArray(key);
        return a == null ? new JSONArray() : a;
    }

    static String why(JSONObject t, String key) {
        JSONObject w = t == null ? null : t.optJSONObject("why");
        String s = w == null ? "" : w.optString(key, "");
        return s.isEmpty() ? "ตอนนี้ใช้ไม่ได้" : s;
    }

    static void press(Context ctx, String b) {
        if (b == null) return;
        SharedPreferences p = BeetleWidgetStore.prefs(ctx);
        JSONObject d = BeetleWidgetStore.data(ctx);
        int tankI = p.getInt("tank", 0) % tankCount(d), cur = p.getInt("cur", 0), opt = p.getInt("opt", 0);
        String mode = p.getString("mode", "menu"), msg = p.getString("msg", "");
        JSONObject t = tank(d, tankI);

        if ("a".equals(b)) {
            if ("menu".equals(mode)) cur = (cur + 1) % MENU.length;
            else if ("sub".equals(mode)) opt = (opt + 1) % Math.max(1, opts(d, t, MENU[cur]).length());
            else mode = "menu";
        } else if ("c".equals(b)) {
            if ("menu".equals(mode)) cur = (cur + MENU.length - 1) % MENU.length;
            else mode = "menu";
        } else if ("b".equals(b)) {
            if (!"menu".equals(mode)) {
                mode = "menu";
            } else {
                String key = MENU[cur];
                if (d == null) {
                    mode = "msg";
                    msg = "เปิดเกมหนึ่งครั้งเพื่อเชื่อมวิดเจ็ต";
                } else if ("stat".equals(key)) {
                    if (t == null || t.optBoolean("empty")) {
                        mode = "msg";
                        msg = "ตู้ว่าง ซื้อหนอนในเกมก่อน";
                    } else mode = "stat";
                } else if ("tank".equals(key)) {
                    tankI = (tankI + 1) % tankCount(d);
                } else if (!"game".equals(key)) {
                    if (opts(d, t, key).length() == 0) {
                        mode = "msg";
                        msg = why(t, key);
                    } else {
                        mode = "sub";
                        opt = 0;
                    }
                }
            }
        }
        p.edit().putInt("tank", tankI).putInt("cur", cur).putInt("opt", opt).putString("mode", mode).putString("msg", msg).apply();
    }

    /* ---------- drawing ---------- */

    static RemoteViews render(Context ctx) {
        RemoteViews v = new RemoteViews(ctx.getPackageName(), R.layout.beetle_widget);
        SharedPreferences p = BeetleWidgetStore.prefs(ctx);
        JSONObject d = BeetleWidgetStore.data(ctx);
        int tankI = p.getInt("tank", 0) % tankCount(d), cur = p.getInt("cur", 0) % MENU.length, opt = p.getInt("opt", 0);
        String mode = p.getString("mode", "menu");
        JSONObject t = tank(d, tankI);

        for (int i = 0; i < ICON_VIEWS.length; i++) {
            boolean on = i == cur;
            v.setInt(ICON_VIEWS[i], "setBackgroundResource", on ? R.drawable.widget_sel : 0);
            v.setInt(ICON_VIEWS[i], "setColorFilter", on ? LCD : INK);
        }

        v.setViewVisibility(R.id.w_page_pet, "menu".equals(mode) ? View.VISIBLE : View.GONE);
        v.setViewVisibility(R.id.w_page_stat, "stat".equals(mode) ? View.VISIBLE : View.GONE);
        v.setViewVisibility(R.id.w_page_list, "sub".equals(mode) || "msg".equals(mode) ? View.VISIBLE : View.GONE);

        int speed = d == null ? 1 : d.optInt("speed", 1);
        v.setTextViewText(R.id.w_head, "ตู้" + (tankI + 1) + "/" + tankCount(d) + " " + (speed == 0 ? "หยุด" : "x" + speed));
        v.setTextViewText(R.id.w_clock, d == null ? "" : d.optString("clock", ""));
        v.setTextViewText(R.id.w_hint, "▶ " + MENU_TH[cur]);

        if (d == null) {
            v.setImageViewResource(R.id.w_pet, R.drawable.ic_w_tank);
            v.setTextViewText(R.id.w_name, "Beetle Bitz");
            v.setTextViewText(R.id.w_stage, "เปิดเกมหนึ่งครั้ง");
            v.setTextViewText(R.id.w_warn, "เพื่อเชื่อมวิดเจ็ต");
        } else {
            Bitmap pet = t == null ? null : BeetleWidgetStore.pet(ctx, tankI);
            if (pet != null) v.setImageViewBitmap(R.id.w_pet, pet);
            else v.setImageViewResource(R.id.w_pet, R.drawable.ic_w_tank);
            v.setTextViewText(R.id.w_name, t == null ? "ตู้ " + (tankI + 1) : t.optString("n"));
            v.setTextViewText(R.id.w_stage, t == null ? "ตู้ว่าง" : t.optString("st"));
            String warn = t == null ? "" : t.optString("warn", "");
            v.setTextViewText(R.id.w_warn, warn.isEmpty() ? "" : "! " + warn);
        }

        if ("stat".equals(mode) && t != null) {
            v.setTextViewText(R.id.w_stat_title, t.optString("n") + " · " + t.optString("sp"));
            JSONArray bars = t.optJSONArray("bars");
            for (int i = 0; i < BAR_VIEWS.length; i++) {
                JSONObject bar = bars == null ? null : bars.optJSONObject(i);
                v.setTextViewText(BAR_VIEWS[i][0], bar == null ? "" : bar.optString("l"));
                v.setProgressBar(BAR_VIEWS[i][1], 100, bar == null ? 0 : bar.optInt("v"), false);
                v.setTextViewText(BAR_VIEWS[i][2], bar == null ? "" : String.valueOf(bar.optInt("v")));
            }
            v.setTextViewText(R.id.w_stat_foot, "ข้อมูลเมื่อ " + DateFormat.getTimeInstance(DateFormat.SHORT).format(new Date(d.optLong("at"))));
        }

        String key = MENU[cur];
        if ("sub".equals(mode)) {
            JSONArray o = opts(d, t, key);
            opt = o.length() == 0 ? 0 : opt % o.length();
            v.setTextViewText(R.id.w_list_title, MENU_TH[cur] + ("speed".equals(key) || t == null ? "" : " · " + t.optString("n")));
            StringBuilder sb = new StringBuilder();
            int from = Math.max(0, Math.min(opt - 1, o.length() - 4));
            for (int i = from; i < Math.min(o.length(), from + 4); i++) {
                JSONObject c = o.optJSONObject(i);
                sb.append(i == opt ? "▶ " : "   ").append(c == null ? "" : c.optString("l")).append('\n');
            }
            v.setTextViewText(R.id.w_list_body, sb.toString().trim());
            v.setTextViewText(R.id.w_list_foot, "A เลื่อน · B ทำเลย (เปิดเกม) · C กลับ");
        } else if ("msg".equals(mode)) {
            v.setTextViewText(R.id.w_list_title, MENU_TH[cur]);
            v.setTextViewText(R.id.w_list_body, p.getString("msg", ""));
            v.setTextViewText(R.id.w_list_foot, "กดปุ่มใดก็ได้เพื่อกลับ");
        }

        v.setOnClickPendingIntent(R.id.w_btn_a, button(ctx, "a"));
        v.setOnClickPendingIntent(R.id.w_btn_c, button(ctx, "c"));
        PendingIntent b = button(ctx, "b");
        if ("sub".equals(mode)) {
            JSONObject c = opts(d, t, key).optJSONObject(opt);
            if (c != null) b = open(ctx, tankI, c.optString("a"), c.optString("v"));
        } else if ("menu".equals(mode) && "game".equals(key)) {
            b = open(ctx, tankI, "open", "");
        }
        v.setOnClickPendingIntent(R.id.w_btn_b, b);
        v.setOnClickPendingIntent(R.id.w_screen, open(ctx, tankI, "open", ""));
        return v;
    }

    static PendingIntent button(Context ctx, String b) {
        Intent i = new Intent(ctx, BeetleWidgetProvider.class).setAction(ACTION_BTN).putExtra("b", b);
        return PendingIntent.getBroadcast(ctx, b.charAt(0), i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    /** Opens the game with beetlebitz://care?t=..&a=..&v=.. ; src/widget.js runs the action. */
    static PendingIntent open(Context ctx, int tank, String a, String val) {
        Uri u = new Uri.Builder().scheme("beetlebitz").authority("care")
            .appendQueryParameter("t", String.valueOf(tank))
            .appendQueryParameter("a", a)
            .appendQueryParameter("v", val)
            .build();
        Intent i = new Intent(Intent.ACTION_VIEW, u, ctx, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        return PendingIntent.getActivity(ctx, 100, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }
}
