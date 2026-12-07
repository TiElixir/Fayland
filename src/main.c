#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/util/log.h>
#include <time.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>

struct wv_server {
    struct wl_display *display;
    struct wlr_backend *backend;
    struct wlr_renderer *renderer;
    struct wlr_allocator *allocator;
    struct wl_event_source *sigint_src;
    struct wl_event_source *sigterm_src;
    struct wlr_scene *scene;
    struct wlr_output_layout *output_layout;
    struct wlr_scene_output_layout *scene_layout;
    struct wlr_scene_rect *background;
    struct wl_listener new_output;
    const char *socket;
};

static int handle_signal(int signal_number, void *data) {
    struct wv_server *server = data;
    wlr_log(WLR_INFO, "Got signal %d, shutting down", signal_number);
    wl_display_terminate(server->display);
    return 0;
}

static void server_new_output(struct wl_listener *listener, void *data) {
    struct wv_server *server = wl_container_of(listener, server, new_output);
    struct wlr_output *wlr_output = data;
    wlr_log(WLR_INFO, "New output: %s", wlr_output->name);

    wlr_output_init_render(wlr_output, server->allocator, server->renderer);

    struct wlr_output_state state;
    wlr_output_state_init(&state);
    wlr_output_state_set_enabled(&state, true);

    struct wlr_output_mode *mode = wlr_output_preferred_mode(wlr_output);
    if (mode != NULL) {
        wlr_output_state_set_mode(&state, mode);
    }

    wlr_output_commit_state(wlr_output, &state);
    wlr_output_state_finish(&state);

    struct wlr_output_layout_output *l_output =
        wlr_output_layout_add_auto(server->output_layout, wlr_output);
    struct wlr_scene_output *scene_output =
        wlr_scene_output_create(server->scene, wlr_output);
    wlr_scene_output_layout_add_output(server->scene_layout, l_output, scene_output);
}


static bool server_init(struct wv_server *server) {
    server->display = wl_display_create();
    if (!server->display) {
        wlr_log(WLR_ERROR, "Failed to create wl_display");
        return false;
    }
    struct wl_event_loop *loop = wl_display_get_event_loop(server->display);

    server->sigint_src = wl_event_loop_add_signal(loop, SIGINT, handle_signal, server);
    server->sigterm_src = wl_event_loop_add_signal(loop, SIGTERM, handle_signal, server);

    server->backend = wlr_backend_autocreate(loop, NULL);
    if (!server->backend) {
        wlr_log(WLR_ERROR, "Failed to create backend");
        return false;
    }

    server->renderer = wlr_renderer_autocreate(server->backend);
    if (!server->renderer) {
        wlr_log(WLR_ERROR, "Failed to create renderer");
        return false;
    }
    if (!wlr_renderer_init_wl_display(server->renderer, server->display)) {
        wlr_log(WLR_ERROR, "Failed to init renderer for wl_display");
        return false;
    }

    server->allocator = wlr_allocator_autocreate(server->backend, server->renderer);
    if (!server->allocator) {
        wlr_log(WLR_ERROR, "Failed to create allocator");
        return false;
    }

    wlr_compositor_create(server->display, 5, server->renderer);
    wlr_subcompositor_create(server->display);
    wlr_data_device_manager_create(server->display);
    server->output_layout=wlr_output_layout_create(server->display);
    server->scene=wlr_scene_create();
    server->scene_layout=wlr_scene_attach_output_layout(server->scene, server->output_layout);


    const float bg_color[4] = {0.5, 0.0, 0.0, 1.0f};
    
    server->new_output.notify = server_new_output;
    wl_signal_add(&server->backend->events.new_output, &server->new_output);

    wlr_scene_rect_create(&server->scene->tree, 8192, 8192, bg_color);

    server->socket = wl_display_add_socket_auto(server->display);
    if (!server->socket) {
        wlr_log(WLR_ERROR, "Failed to create Wayland socket");
        return false;
    }

    if (!wlr_backend_start(server->backend)) {
        wlr_log(WLR_ERROR, "Failed to start backend");
        return false;
    }

    return true;
}

static void server_cleanup(struct wv_server *server) {
    if (server->sigint_src) wl_event_source_remove(server->sigint_src);
    if (server->sigterm_src) wl_event_source_remove(server->sigterm_src);
    if (server->display) wl_display_destroy_clients(server->display);
    if (server->new_output.notify) wl_list_remove(&server->new_output.link);   // moved up
    if (server->scene) wlr_scene_node_destroy(&server->scene->tree.node);      // moved up
    if (server->allocator) wlr_allocator_destroy(server->allocator);
    if (server->renderer) wlr_renderer_destroy(server->renderer);
    if (server->backend) wlr_backend_destroy(server->backend);
    if (server->display) wl_display_destroy(server->display);
}

int main(void) {
    struct wv_server server = {0};
    wlr_log_init(WLR_DEBUG, NULL);

    if (!server_init(&server)) {
        server_cleanup(&server);
        return 1;
    }

    setenv("WAYLAND_DISPLAY", server.socket, true);
    wlr_log(WLR_INFO, "WayView running on WAYLAND_DISPLAY=%s", server.socket);

    wl_display_run(server.display);

    server_cleanup(&server);
    return 0;
}