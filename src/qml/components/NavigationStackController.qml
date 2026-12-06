import QtQuick
import QtQuick.Controls as Controls

Item {
    id: root

    property var navigationController: null
    property var initialPage: null
    property var initialRoute: ({ section: "overview", contextSection: "context-overview", workspaceId: "" })
    property var routeResolver: null
    property var routeDescriptors: []
    property var pendingRoutes: []

    function routeDescriptor(section, contextSection, workspaceId) {
        return {
            section: String(section || "overview"),
            contextSection: String(contextSection || "context-overview"),
            workspaceId: String(workspaceId || "")
        }
    }

    function sameRoute(a, b) {
        return a && b
                && a.section === b.section
                && a.contextSection === b.contextSection
                && a.workspaceId === b.workspaceId
    }

    function resolvePage(route) {
        if (typeof root.routeResolver !== "function")
            return null
        return root.routeResolver(route.section, route.contextSection)
    }

    function resetRouteStack(route) {
        const page = root.resolvePage(route)
        const properties = route.section === "context" ? { workspaceId: route.workspaceId } : {}
        stack.clear(Controls.StackView.Immediate)
        if (page)
            stack.push(page, properties, Controls.StackView.Immediate)
        root.routeDescriptors = [root.routeDescriptor(route.section, route.contextSection,
                                                       route.workspaceId)]
    }

    function pushRoute(route) {
        if (stack.depth !== root.routeDescriptors.length) {
            root.resetRouteStack(route)
            return
        }

        const page = root.resolvePage(route)
        if (!page) {
            root.resetRouteStack(route)
            return
        }
        const properties = route.section === "context" ? { workspaceId: route.workspaceId } : {}
        const item = stack.push(page, properties)
        if (!item) {
            root.resetRouteStack(route)
            return
        }
        root.routeDescriptors = root.routeDescriptors.concat([
            root.routeDescriptor(route.section, route.contextSection, route.workspaceId)
        ])
    }

    function popToRoute(route) {
        if (stack.depth !== root.routeDescriptors.length) {
            root.resetRouteStack(route)
            return
        }

        let targetIndex = root.routeDescriptors.length - 2
        while (targetIndex >= 0 && !root.sameRoute(root.routeDescriptors[targetIndex], route))
            targetIndex -= 1

        if (targetIndex < 0) {
            root.resetRouteStack(route)
            return
        }

        const pagesToPop = root.routeDescriptors.length - targetIndex - 1
        if (pagesToPop === 1) {
            stack.pop()
        } else {
            for (let i = 0; i < pagesToPop; ++i)
                stack.pop(Controls.StackView.Immediate)
        }
        root.routeDescriptors = root.routeDescriptors.slice(0, targetIndex + 1)
    }

    function applyRoute(route) {
        const controller = root.navigationController
        if (controller && route.transition === controller.pushTransition) {
            root.pushRoute(route)
        } else if (controller && route.transition === controller.popTransition) {
            root.popToRoute(route)
        } else {
            root.resetRouteStack(route)
        }
    }

    function processPendingRoutes() {
        if (stack.busy || root.pendingRoutes.length === 0)
            return

        const next = root.pendingRoutes[0]
        root.pendingRoutes = root.pendingRoutes.slice(1)
        root.applyRoute(next)
        if (!stack.busy && root.pendingRoutes.length > 0)
            Qt.callLater(root.processPendingRoutes)
    }

    Connections {
        target: root.navigationController
        function onApplied(section, contextSection, workspaceId, routeTransition) {
            const route = root.routeDescriptor(section, contextSection, workspaceId)
            route.transition = routeTransition
            if (routeTransition === root.navigationController.resetTransition)
                root.pendingRoutes = [route]
            else
                root.pendingRoutes = root.pendingRoutes.concat([route])
            root.processPendingRoutes()
        }
    }

    Controls.StackView {
        id: stack
        objectName: "navigationStack"
        anchors.fill: parent
        initialItem: root.initialPage

        onBusyChanged: {
            if (!busy)
                Qt.callLater(root.processPendingRoutes)
        }
    }

    Component.onCompleted: {
        root.routeDescriptors = [root.routeDescriptor(root.initialRoute.section,
                                                       root.initialRoute.contextSection,
                                                       root.initialRoute.workspaceId)]
    }
}
