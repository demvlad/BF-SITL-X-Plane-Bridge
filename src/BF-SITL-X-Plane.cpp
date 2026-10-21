#include <stdio.h>
#include <string.h>
#include <XPLMUtilities.h>
#include <XPLMMenus.h>
#include <XPLMProcessing.h>
#include "BetaflightLink.h"
#include "XPlaneAdapter.h"
#include "XmlSetup.h"

static CBetaflightLink *betaFlightLink;
static CXPlaneAdapter *xplaneAdapter;
static XPLMFlightLoopID loopId;
static CXmlSetup *setupData;

PLUGIN_API int XPluginStart(char *        outName,
                            char *        outSig,
                            char *        outDesc)
{
    strcpy(outName, "BetaflightXPlanePlugin");
    strcpy(outSig, "SITL.Betaflight.XPlanePlugin");
    strcpy(outDesc, "Betaflight SITL <-> X-Plane plugin");
    return true;
}

PLUGIN_API void XPluginStop(void)
{
    betaFlightLink->Terminate();
    XPLMDestroyFlightLoop(loopId);

    if (betaFlightLink != NULL) {
        delete betaFlightLink;
        betaFlightLink = NULL;
    }
    if (xplaneAdapter != NULL) {
        delete xplaneAdapter;
        xplaneAdapter = NULL;
    }
    if (setupData != NULL) {
        delete setupData;
        setupData = NULL;
    }
}

PLUGIN_API void XPluginDisable(void)
{
}

static float floop_cb(float elapsed1, float elapsed2, int ctr, void* refcon)
{
    if (betaFlightLink == NULL || xplaneAdapter == NULL) {
        return 0.0f;
    }

    betaFlightLink->receiveMotorCommands();
    xplaneAdapter->Update(elapsed1);
    betaFlightLink->sendFlightState();

    return -1.0f;
}

static void InitFlightLoop(void)
{
    XPLMCreateFlightLoop_t params;
    params.structSize = sizeof(XPLMCreateFlightLoop_t);
    params.callbackFunc = &floop_cb;
    params.phase = xplm_FlightLoop_Phase_AfterFlightModel;
    params.refcon = NULL;
    loopId = XPLMCreateFlightLoop(&params);
    XPLMScheduleFlightLoop(loopId, -1, true);
}

static std::vector<std::string> gStringPool;
static void menu_handler(void *in_menu_ref, void *in_item_ref)
{
    unsigned int actionIdx = (unsigned int)in_item_ref;
    const char* action = gStringPool[actionIdx].c_str();
    if (!strcmp(action, "RestartSITL")) {
        betaFlightLink->Restart();
    } else if (!strcmp(action, "ThrowPlane")) {
        xplaneAdapter->planeLaunch();
    } else {
        betaFlightLink->setMode(action);
    }
}

static size_t poolString(const std::string& s)
{
    gStringPool.push_back(s);
    return gStringPool.size() - 1;
}

static void buildMenu(const pugi::xml_node& node, XPLMMenuID parentMenu)
{
    for (pugi::xml_node child = node.first_child(); child; child = child.next_sibling()) {
        const std::string name = child.name();
        if (name == "Item") {
            const char* label = child.attribute("label").as_string("");
            size_t actionIdx = poolString(child.attribute("mode").as_string(""));
            if (*label) {
                XPLMAppendMenuItem(parentMenu, label, (void*)actionIdx, 1);
            }
        } else if (name == "Separator") {
            XPLMAppendMenuSeparator(parentMenu);
        } else if (name == "Submenu") {
            const char* subName = child.attribute("name").as_string("");
            if (!*subName) {
                continue;
            }

            int idx = XPLMAppendMenuItem(parentMenu, subName, NULL, 1);

            XPLMMenuID subMenu = XPLMCreateMenu(
                subName,
                parentMenu,
                idx,
                menu_handler,
                NULL
            );
            if (!subMenu) {
                continue;
            }

            buildMenu(child, subMenu);
        }
    }
}

static void CreateBetaflightMenu()
{
    pugi::xml_node menu = setupData->getMenu();
    const char *menuName = menu.attribute("name").as_string("Betaflight");
    int menu_container_idx = XPLMAppendMenuItem(XPLMFindPluginsMenu(), menuName, 0, 0);
    XPLMMenuID rootMenu = XPLMCreateMenu("SITL", XPLMFindPluginsMenu(), menu_container_idx, menu_handler, NULL);
    buildMenu(menu, rootMenu);
}

PLUGIN_API int XPluginEnable(void)
{
    setupData = new CXmlSetup;
    betaFlightLink = new CBetaflightLink(setupData);
    xplaneAdapter = new CXPlaneAdapter(betaFlightLink, setupData);

    betaFlightLink->Initialize();
    xplaneAdapter->Initialize();

    InitFlightLoop();
    CreateBetaflightMenu();

    return 1;
}

PLUGIN_API void XPluginReceiveMessage(
                    XPLMPluginID    inFromWho,
                    int                inMessage,
                    void *            inParam)
{

}
