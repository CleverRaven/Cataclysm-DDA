package com.cleverraven.cataclysmdda;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Set;

import android.content.Context;
import android.os.Build;
import android.preference.PreferenceManager;
import android.util.Log;

public final class GamePaths {
    private static final String TAG = "CDDA";
    private static final String MIGRATED_TO_PREFERENCE = "userDirMigratedTo";

    private static final String[] MIGRATED_DIRECTORIES = {
        "config", "save", "mods", "sound", "font", "templates", "memorial", "achievements", "graveyard"
    };

    private GamePaths() {
    }

    public static File installRoot(Context context) {
        File dir = context.getExternalFilesDir(null);
        return dir != null ? dir : context.getFilesDir();
    }

    public static File userRoot(Context context) {
        File media = mediaRoot(context);
        if (media == null) {
            return installRoot(context);
        }
        File root = new File(media, "files");
        if (root.isDirectory() || root.mkdirs()) {
            return root;
        }
        Log.w(TAG, "Cannot create " + root + ", falling back to app-specific storage");
        return installRoot(context);
    }

    public static File activeUserRoot(Context context) {
        return isUserDirMigrated(context) ? userRoot(context) : installRoot(context);
    }

    public static boolean isUserDirMigrated(Context context) {
        String migratedTo = PreferenceManager.getDefaultSharedPreferences(context).getString(MIGRATED_TO_PREFERENCE, "");
        return userRoot(context).getAbsolutePath().equals(migratedTo);
    }

    public static boolean migrateUserDir(Context context) {
        File oldRoot = installRoot(context);
        File newRoot = userRoot(context);
        if (oldRoot.getAbsolutePath().equals(newRoot.getAbsolutePath())) {
            return markMigrated(context);
        }

        for (String name : MIGRATED_DIRECTORIES) {
            File source = new File(oldRoot, name);
            File target = new File(newRoot, name);
            if (!source.exists()) {
                continue;
            }
            try {
                copyRecursive(source, target);
            } catch (IOException e) {
                Log.e(TAG, "Failed to copy " + source + " to " + target, e);
                return false;
            }
        }

        try {
            copyCustomTilesets(context, new File(oldRoot, "gfx"), new File(newRoot, "gfx"));
        } catch (IOException e) {
            Log.e(TAG, "Failed to copy custom tilesets", e);
            return false;
        }

        return markMigrated(context);
    }

    private static boolean markMigrated(Context context) {
        boolean saved = PreferenceManager.getDefaultSharedPreferences(context).edit()
                        .putString(MIGRATED_TO_PREFERENCE, userRoot(context).getAbsolutePath())
                        .commit();
        if (!saved) {
            Log.e(TAG, "Could not save user directory migration state");
        }
        return saved;
    }

    private static File mediaRoot(Context context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) {
            return null;
        }
        File[] mediaDirs = context.getExternalMediaDirs();
        if (mediaDirs == null || mediaDirs.length == 0) {
            return null;
        }
        String installVolume = volumeOf(installRoot(context));
        for (File dir : mediaDirs) {
            if (dir != null && volumeOf(dir).equals(installVolume)) {
                return dir;
            }
        }
        for (File dir : mediaDirs) {
            if (dir != null) {
                return dir;
            }
        }
        return null;
    }

    private static String volumeOf(File path) {
        String absolute = path.getAbsolutePath();
        int android = absolute.indexOf(File.separator + "Android" + File.separator);
        return android > 0 ? absolute.substring(0, android) : absolute;
    }

    private static void copyCustomTilesets(Context context, File oldGfx, File newGfx)
    throws IOException {
        if (!oldGfx.exists()) {
            return;
        }
        File[] children = oldGfx.listFiles();
        if (children == null) {
            throw new IOException("Cannot list directory " + oldGfx);
        }
        Set<String> bundled = new HashSet<>();
        try {
            bundled.addAll(Arrays.asList(context.getAssets().list("gfx")));
        } catch (IOException e) {
            throw new IOException("Could not list bundled tilesets", e);
        }
        for (File child : children) {
            if (bundled.contains(child.getName())) {
                continue;
            }
            File target = new File(newGfx, child.getName());
            copyRecursive(child, target);
        }
    }

    private static void copyRecursive(File source, File target) throws IOException {
        if (source.isDirectory()) {
            if (target.exists() && !target.isDirectory()) {
                throw new IOException("Cannot merge directory into file " + target);
            }
            if (!target.isDirectory() && !target.mkdirs() && !target.isDirectory()) {
                throw new IOException("Cannot create directory " + target);
            }
            File[] children = source.listFiles();
            if (children == null) {
                throw new IOException("Cannot list directory " + source);
            }
            for (File child : children) {
                copyRecursive(child, new File(target, child.getName()));
            }
        } else if (target.exists()) {
            if (!target.isFile()) {
                throw new IOException("Cannot copy file over directory " + target);
            }
        } else {
            copyFile(source, target);
        }
    }

    private static void copyFile(File source, File target) throws IOException {
        File parent = target.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs() && !parent.isDirectory()) {
            throw new IOException("Cannot create directory " + parent);
        }
        File temporary = File.createTempFile("cdda-" + target.getName(), ".tmp", parent);
        try (InputStream in = new FileInputStream(source);
              OutputStream out = new FileOutputStream(temporary)) {
            byte[] buffer = new byte[64 * 1024];
            int read;
            while ((read = in.read(buffer)) != -1) {
                out.write(buffer, 0, read);
            }
        } catch (IOException e) {
            temporary.delete();
            throw e;
        }
        temporary.setLastModified(source.lastModified());
        if (!temporary.renameTo(target)) {
            temporary.delete();
            throw new IOException("Cannot finish copying " + target);
        }
    }

}
