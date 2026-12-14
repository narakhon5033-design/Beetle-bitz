package com.beetlebitz.app.widget;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.util.Base64;
import java.io.File;
import java.io.FileOutputStream;
import org.json.JSONArray;
import org.json.JSONObject;

/** Where the widget keeps the game snapshot and its own menu state. */
final class BeetleWidgetStore {
    static final String PREFS = "beetle_widget";
    private static final String PNG = "data:image/png;base64,";

    private BeetleWidgetStore() {}

    static SharedPreferences prefs(Context ctx) {
        return ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
    }

    /** Saves the snapshot. Pet pictures are written as files so the stored JSON stays small. */
    static void save(Context ctx, String json) throws Exception {
        JSONObject d = new JSONObject(json);
        JSONArray tanks = d.optJSONArray("tanks");
        File dir = new File(ctx.getFilesDir(), "widget");
        if (!dir.exists()) dir.mkdirs();
        if (tanks != null) {
            for (int i = 0; i < tanks.length(); i++) {
                JSONObject t = tanks.getJSONObject(i);
                String img = t.optString("img", "");
                File f = new File(dir, "t" + i + ".png");
                if (img.startsWith(PNG)) {
                    byte[] bytes = Base64.decode(img.substring(PNG.length()), Base64.DEFAULT);
                    try (FileOutputStream out = new FileOutputStream(f)) {
                        out.write(bytes);
                    }
                } else if (f.exists()) {
                    f.delete();
                }
                t.remove("img");
            }
        }
        // New data from the game: go back to the main screen of the widget.
        prefs(ctx).edit().putString("data", d.toString()).putString("mode", "menu").putInt("opt", 0).apply();
    }

    static JSONObject data(Context ctx) {
        String s = prefs(ctx).getString("data", null);
        if (s == null) return null;
        try {
            return new JSONObject(s);
        } catch (Exception e) {
            return null;
        }
    }

    /** The pet picture, enlarged by whole steps without smoothing so the pixels stay sharp. */
    static Bitmap pet(Context ctx, int tank) {
        File f = new File(new File(ctx.getFilesDir(), "widget"), "t" + tank + ".png");
        if (!f.exists()) return null;
        Bitmap src = BitmapFactory.decodeFile(f.getAbsolutePath());
        if (src == null) return null;
        int k = Math.max(1, 160 / Math.max(src.getWidth(), src.getHeight()));
        return k == 1 ? src : Bitmap.createScaledBitmap(src, src.getWidth() * k, src.getHeight() * k, false);
    }
}
