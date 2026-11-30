#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QMainWindow>
#include "rtmp-dock.h"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("multi-rtmp-pro", "en-US")

bool obs_module_load(void) {
    obs_frontend_push_ui_translation(obs_module_get_string);
    
    QMainWindow *mainWindow = (QMainWindow *)obs_frontend_get_main_window();
    MultiRtmpDock *dock = new MultiRtmpDock(mainWindow);
    obs_frontend_add_dock_by_id("multi_rtmp_pro_dock", "Multi-RTMP Pro", dock);
    
    obs_frontend_pop_ui_translation();
    return true;
}

void obs_module_unload(void) {}


