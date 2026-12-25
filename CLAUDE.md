# Notas para asistentes de IA

## Glosario

- **Docker / docker**: en este proyecto, un *docker* es un panel acoplable de la interfaz (dock widget de Qt). Las clases base son `BaseDocker` (`app/src/basedocker.h`), que hereda de `QDockWidget`. Los dockers concretos son, por ejemplo, `ToolBoxDocker`, `BrushPresetsDocker`, `LayerPanel`, `Timeline`, `ColorBox`. **No tiene relación con Docker, el contenedor.**
- Los dockers se crean y se añaden a la ventana en `MainWindow2::createDockers()` (`app/src/mainwindow2.cpp`).
- Las llamadas a `addDockWidget`, `QDockWidget`, `Qt::DockWidgetArea` y similares son API de Qt y no se renombran.
