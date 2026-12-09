#include <memory>
#include <pybind11/functional.h>
#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <payload/struct.hpp>
#include <user.hpp>
#include <transport/manager.hpp>
#include <payload/manager.hpp>
#include <log.hpp>

namespace py = pybind11;

PYBIND11_MODULE(_p2p_uplug, m){
  py::class_<Log>(m, "Log")
    .def("init", &Log::init);

  py::class_<Message>(m, "Message")
    .def("user_name", &Message::user_name)
    .def("buffer", &Message::buffer);

  py::class_<Database, std::shared_ptr<Database>>(m, "Database")
    .def(py::init<>())
    .def("load", &Database::load)
    .def("save", &Database::save, py::call_guard<py::gil_scoped_release>());

  py::class_<UserManager>(m, "UserManager")
    .def(py::init<>()) .def("init_user", &UserManager::init_user, py::arg("passwd"))
    .def_readwrite("ok", &UserManager::ok);

  py::class_<TransportManager>(m, "TransportManager")
    .def(py::init<std::shared_ptr<Database>>());

  py::class_<PayloadManager>(m, "PayloadManager")
    .def(py::init<Database&, TransportManager&, UserManager&>())
    .def("post", &PayloadManager::post, py::arg("msg"), py::arg("pwd"),
        py::call_guard<py::gil_scoped_release>())
    .def("set_on_payload", &PayloadManager::set_on_payload, py::arg("lambda"));
}
