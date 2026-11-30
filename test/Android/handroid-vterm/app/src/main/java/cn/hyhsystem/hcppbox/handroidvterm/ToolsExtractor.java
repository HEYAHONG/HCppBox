package cn.hyhsystem.hcppbox.handroidvterm;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.content.res.AssetManager;
import android.os.Build;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * 从APK assets中解压htools工具。
 *
 * assets目录结构：tools/&lt;abi&gt;/&lt;tool&gt;
 * 第一次运行（或版本变化）时解压到 files/tools/&lt;abi&gt;/。
 * 工具列表完全由assets内容决定，不在代码中写死。
 */
public final class ToolsExtractor {

    private static final String TAG = "handroid-vterm";
    private static final String PREFS_NAME = "htools";
    private static final String PREF_MARKER = "extract_marker";

    private ToolsExtractor() {
    }

    public static String extractTools(Context context) {
        AssetManager assets = context.getAssets();
        /*
         * 按设备支持的ABI顺序查找assets中实际存在的工具架构。
         * 例如APK只打包了x86工具时，在x86_64设备上可以回退到x86。
         */
        String abi = null;
        String assetDir = null;
        String[] entries = null;
        for (String supportedAbi : Build.SUPPORTED_ABIS) {
            String candidateDir = "tools/" + supportedAbi;
            try {
                String[] candidateEntries = assets.list(candidateDir);
                if (candidateEntries != null && candidateEntries.length > 0) {
                    abi = supportedAbi;
                    assetDir = candidateDir;
                    entries = candidateEntries;
                    break;
                }
            } catch (IOException e) {
                Log.w(TAG, "list assets failed: " + candidateDir, e);
            }
        }
        if (abi == null || entries == null || entries.length == 0) {
            Log.i(TAG, "no tools assets for supported ABIs: " + Build.SUPPORTED_ABIS);
            return "";
        }

        int versionCode = 0;
        try {
            PackageInfo info = context.getPackageManager().getPackageInfo(context.getPackageName(), 0);
            versionCode = info.versionCode;
        } catch (Exception ignored) {
        }

        StringBuilder markerBuilder = new StringBuilder();
        markerBuilder.append(versionCode).append(':').append(abi).append(':').append(entries.length);
        for (String entry : entries) {
            markerBuilder.append(':').append(entry);
        }
        String marker = markerBuilder.toString();

        SharedPreferences prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
        File destDir = new File(new File(context.getFilesDir(), "tools"), abi);
        if (marker.equals(prefs.getString(PREF_MARKER, "")) && destDir.isDirectory()) {
            return destDir.getAbsolutePath();
        }

        deleteRecursive(destDir);
        if (!destDir.mkdirs() && !destDir.isDirectory()) {
            Log.w(TAG, "mkdir failed: " + destDir);
            return "";
        }

        try {
            for (String entry : entries) {
                copyAsset(assets, assetDir + "/" + entry, new File(destDir, entry));
            }
        } catch (IOException e) {
            Log.w(TAG, "extract tools failed", e);
            return "";
        }

        prefs.edit().putString(PREF_MARKER, marker).apply();
        return destDir.getAbsolutePath();
    }

    private static void copyAsset(AssetManager assets, String assetPath, File dest) throws IOException {
        File parent = dest.getParentFile();
        if (parent != null && !parent.exists()) {
            parent.mkdirs();
        }
        try (InputStream in = assets.open(assetPath);
             OutputStream out = new FileOutputStream(dest)) {
            byte[] buffer = new byte[8192];
            int length;
            while ((length = in.read(buffer)) > 0) {
                out.write(buffer, 0, length);
            }
        }
        dest.setReadable(true, false);
        dest.setExecutable(true, false);
    }

    private static void deleteRecursive(File file) {
        if (file == null || !file.exists()) {
            return;
        }
        if (file.isDirectory()) {
            File[] children = file.listFiles();
            if (children != null) {
                for (File child : children) {
                    deleteRecursive(child);
                }
            }
        }
        file.delete();
    }
}
