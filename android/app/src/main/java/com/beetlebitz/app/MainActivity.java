package com.beetlebitz.app;

import android.os.Bundle;
import com.beetlebitz.app.widget.BeetleWidgetPlugin;
import com.getcapacitor.BridgeActivity;

public class MainActivity extends BridgeActivity {
    @Override
    public void onCreate(Bundle savedInstanceState) {
        registerPlugin(BeetleWidgetPlugin.class); // home-screen widget
        super.onCreate(savedInstanceState);
    }
}
