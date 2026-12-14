package com.beetlebitz.app.widget;

import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;

/** Receives the rearing-box snapshot from the game (src/widget.js) and redraws the widget. */
@CapacitorPlugin(name = "BeetleWidget")
public class BeetleWidgetPlugin extends Plugin {

    @PluginMethod
    public void update(PluginCall call) {
        String data = call.getString("data");
        if (data == null) {
            call.reject("data is required");
            return;
        }
        try {
            BeetleWidgetStore.save(getContext(), data);
            BeetleWidgetProvider.refreshAll(getContext());
            call.resolve();
        } catch (Exception e) {
            call.reject("widget update failed", e);
        }
    }
}
