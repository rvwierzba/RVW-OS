var dock = new Panel
dock.location = "bottom"
dock.alignment = "center"
dock.lengthMode = "fit"
dock.height = 72
dock.floating = "always"
dock.hiding = "none"
dock.addWidget("org.libernt.earzu.start")
dock.addWidget("org.kde.plasma.icontasks")

var tray = new Panel
tray.location = "bottom"
tray.alignment = "right"
tray.lengthMode = "fit"
tray.height = 72
tray.addWidget("org.kde.plasma.systemtray")
tray.addWidget("org.kde.plasma.digitalclock")
