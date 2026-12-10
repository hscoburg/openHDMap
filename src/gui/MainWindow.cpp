#include "MainWindow.h"

#include "MeshWindow.h"
#include "JobMonitorWidget.h"
#include "utils/Bridge.h"
#include "utils/ExportDialog.h"
#include "utils/SettingsDefaults.h"
#include "utils/SettingsDialog.h"
#include "core/parse_functions.h"
#include "../core/WorkerPool.h"
#include "plugins/DownloadPlugin/DownloadPluginManager.h"
#include "plugins/DownloadPlugin/IDownloadPlugin.h"
#include "core/ExportPluginHandler.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QLabel>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QDockWidget>
#include <QUrl>
#include <QVariant>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QSettings>
#include <QWebEngineView>
#include <QSet>

#include <memory>

namespace {

QStringList cellNamesFromJsResult(const QVariant& result) {
	QStringList cells;
	if (result.canConvert<QVariantList>()) {
		const auto list = result.toList();
		cells.reserve(list.size());
		for (const QVariant& value : list) {
			const QString cell = value.toString();
			if (!cell.isEmpty()) {
				cells << cell;
			}
		}
	} else {
		const QString single = result.toString();
		if (!single.isEmpty()) {
			cells << single;
		}
	}
	return cells;
}

QString gmlEvenCoord(const QString& cellName) {
	static const QRegularExpression re(R"((\d+)_(\d+))");
	const QRegularExpressionMatch match = re.match(cellName);
	if (!match.hasMatch()) {
		return cellName;
	}
	int x = match.captured(1).toInt();
	int y = match.captured(2).toInt();
	if (x % 2 != 0) {
		--x;
	}
	if (y % 2 != 0) {
		--y;
	}
	return QStringLiteral("%1_%2").arg(x).arg(y);
}

// CityGML einer Zelle: eigene Datei (1-km-Kacheln, z. B. NRW), sonst die 2-km-Kachel (Bayern).
QString gmlPathForCell(const QString& cell, const QString& glmFolder) {
	const QString own = QDir(glmFolder).filePath(cell + ".gml");
	if (QFile::exists(own)) {
		return own;
	}
	return findGMLFileForCell(gmlEvenCoord(cell), glmFolder);
}

QString meshTabLabel(const QString& cell) {
	return QStringLiteral("Mesh %1").arg(cell);
}

QString createAllPreviewLabel(const QStringList& cells) {
	if (cells.isEmpty()) {
		return QObject::tr("No cells");
	}
	if (cells.size() == 1) {
		return cells.first();
	}
	const int maxPreview = 3;
	QStringList preview = cells.mid(0, maxPreview);
	if (cells.size() <= maxPreview) {
		return preview.join(", ");
	}
	return QObject::tr("%1 … (+%2)")
		.arg(preview.join(", "))
		.arg(cells.size() - maxPreview);
}

constexpr const char kSelectedCellsScript[] =
	"(typeof selectedCells !== 'undefined' && selectedCells.length > 0)\n"
	"    ? selectedCells.map(c => Math.floor(c.x0/1000) + '_' + Math.floor(c.y0/1000))\n"
	"    : []";

QString jobTypeLabel(JobType type) {
	switch (type) {
		case JobType::Terrain: return QStringLiteral("Terrain");
		case JobType::Buildings: return QStringLiteral("Buildings");
		case JobType::Vegetation: return QStringLiteral("Vegetation");
		case JobType::Export: return QStringLiteral("Export");
		case JobType::Download: return QStringLiteral("Download");
		case JobType::CreateAll: return QStringLiteral("Create all");
	}
	return QStringLiteral("Job");
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
		: QMainWindow(parent),
			workingDir(SettingsDefaults::defaultWorkingDir()),
		tabWidget(new QTabWidget(this)),
	  downloadPluginManager(new DownloadPluginManager(this)),
	  exportPluginHandler(new ExportPluginHandler(this)),
	  exportStatusLabel(nullptr),
	  workerPool(new WorkerPool(this))
{
	setWindowTitle("openHDMap");
	setMinimumSize(800, 600);
	resize(1024, 768);

	setStatusBar(new QStatusBar(this));
	statusBar()->showMessage("Map source: © OpenStreetMap contributors");

	tabWidget->setTabsClosable(true);
	setCentralWidget(tabWidget);

	const bool disableMapView = !qEnvironmentVariable("OPENHDMAP_DISABLE_MAP").isEmpty();
	if (disableMapView) {
		auto* placeholder = new QLabel(tr("Map disabled via OPENHDMAP_DISABLE_MAP for diagnostics."), this);
		placeholder->setAlignment(Qt::AlignCenter);
		placeholder->setWordWrap(true);
		tabWidget->addTab(placeholder, "Map");
		qWarning() << "[MainWindow] Map view disabled via OPENHDMAP_DISABLE_MAP";
	} else {
		mapView = new QWebEngineView(this);
		bridge = new Bridge(this);
		bridge->setWorkingDir(workingDir);
		auto* channel = new QWebChannel(mapView->page());
		channel->registerObject(QStringLiteral("qtBridge"), bridge);
		mapView->page()->setWebChannel(channel);
		mapView->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
		connect(mapView, &QWebEngineView::loadStarted, this, [this]() {
			qInfo() << "[MainWindow] Map page load started";
			if (statusBar()) {
				statusBar()->showMessage(tr("Loading map..."));
			}
		});
		connect(mapView, &QWebEngineView::loadFinished, this, [this](bool ok) {
			qInfo() << "[MainWindow] Map page load finished:" << ok;
			if (statusBar()) {
				statusBar()->showMessage(ok
					? tr("Map source: © OpenStreetMap contributors")
					: tr("Map page failed to load"), 5000);
			}
		});
		connect(mapView->page(), &QWebEnginePage::renderProcessTerminated, this,
			[this](QWebEnginePage::RenderProcessTerminationStatus status, int exitCode) {
				qWarning() << "[MainWindow] Map render process terminated" << status << exitCode;
				if (statusBar()) {
					statusBar()->showMessage(tr("Map renderer crashed"), 5000);
				}
			});

		QString htmlPath = QDir(QDir::currentPath()).filePath("src/gui/map.html");
		if (!QFile::exists(htmlPath)) {
			htmlPath = QDir(QCoreApplication::applicationDirPath()).filePath("map.html");
		}
		const bool minimalMapView = !qEnvironmentVariable("OPENHDMAP_MINIMAL_MAP").isEmpty();
		if (minimalMapView) {
			QTimer::singleShot(0, this, [this]() {
				if (!mapView) {
					return;
				}
				qInfo() << "[MainWindow] Loading minimal diagnostic map page";
				mapView->setHtml(
					QStringLiteral("<!DOCTYPE html><html><body style='font-family:sans-serif;padding:24px'>"
					"<h2>Map diagnostics</h2><p>Minimal WebEngine page loaded.</p></body></html>"),
					QUrl(QStringLiteral("about:blank")));
			});
		} else if (QFile::exists(htmlPath)) {
			QTimer::singleShot(0, this, [this, htmlPath]() {
				if (!mapView) {
					return;
				}
				qInfo() << "[MainWindow] Loading map from" << htmlPath;
				mapView->load(QUrl::fromLocalFile(htmlPath));
			});
		} else {
			qWarning() << "[MainWindow] map.html not found at" << htmlPath;
		}
		tabWidget->addTab(mapView, "Map");
	}

	auto* jobDock = new QDockWidget(tr("Jobs"), this);
	jobDock->setObjectName("JobMonitorDock");
	jobMonitorWidget = new JobMonitorWidget(jobDock);
	jobMonitorWidget->setWorkerPool(workerPool);
	jobDock->setWidget(jobMonitorWidget);
	addDockWidget(Qt::RightDockWidgetArea, jobDock);

	connect(tabWidget, &QTabWidget::tabCloseRequested, this, [this](int idx) {
		if (idx == 0) {
			return;
		}
		QWidget* widget = tabWidget->widget(idx);
		tabWidget->removeTab(idx);
		widget->deleteLater();
	});

	setupWorkerPoolConnections();

	{
		QSettings settings = SettingsDefaults::userSettings();
		SettingsDefaults::ensureDefaults(settings);
		workingDir = settings.value(SettingsDefaults::Keys::WorkingDir, SettingsDefaults::defaultWorkingDir()).toString();
		if (bridge) {
			bridge->setWorkingDir(workingDir);
		}
		if (workerPool) {
			const int maxThreads = settings.value(SettingsDefaults::Keys::WorkerPoolMaxThreads,
				SettingsDefaults::WorkerPool::maxThreads()).toInt();
			workerPool->setMaxThreadCount(maxThreads);
		}
	}

	auto* menu = menuBar();

	QMenu* fileMenu = menu->addMenu(tr("File"));
	QAction* exitAction = fileMenu->addAction(tr("Exit"));
	QAction* settingsAction = fileMenu->addAction(tr("Settings"));
	QAction* helpAction = fileMenu->addAction(tr("Help"));
	QAction* aboutAction = fileMenu->addAction(tr("About"));
	connect(settingsAction, &QAction::triggered, this, &MainWindow::openSettingsDialog);

	QMenu* layerMenu = menu->addMenu(tr("Map Layer"));
	QAction* osmAction = layerMenu->addAction(tr("OSM"));
	QAction* satAction = layerMenu->addAction(tr("Satellite"));

	QMenu* createMenuBar = menu->addMenu(tr("Create"));
	QAction* createAllAction = createMenuBar->addAction(tr("Create All"));
	createMenuBar->addSeparator();
	createTerrainAction = createMenuBar->addAction(tr("Create Terrain"));
	createBuildingsAction = createMenuBar->addAction(tr("Create Buildings"));
	createVegetationAction = createMenuBar->addAction(tr("Create Vegetation"));

	QToolBar* mainToolBar = new QToolBar(tr("Main Toolbar"), this);
	addToolBar(Qt::TopToolBarArea, mainToolBar);

	QAction* settingsToolbarAction = new QAction(QIcon::fromTheme("preferences-system"), tr("Settings"), this);
	connect(settingsToolbarAction, &QAction::triggered, this, &MainWindow::openSettingsDialog);
	mainToolBar->addAction(settingsToolbarAction);

	QAction* toolbarDownloadAction = new QAction(QIcon::fromTheme("download"), tr("Download"), this);
	mainToolBar->addAction(toolbarDownloadAction);

	auto* createAllButton = new QToolButton(this);
	createAllButton->setText(tr("Create All"));
	createAllButton->setPopupMode(QToolButton::MenuButtonPopup);
	auto* createPopupMenu = new QMenu(this);
	createPopupMenu->addAction(createTerrainAction);
	createPopupMenu->addAction(createBuildingsAction);
	createPopupMenu->addAction(createVegetationAction);
	createAllButton->setMenu(createPopupMenu);
	mainToolBar->addWidget(createAllButton);

	auto* exportButton = new QToolButton(this);
	exportButton->setText(tr("Export"));
	exportButton->setPopupMode(QToolButton::MenuButtonPopup);
	auto* exportPopupMenu = new QMenu(this);
	QAction* exportAllAction = exportPopupMenu->addAction(tr("Export All"));
	exportButton->setMenu(exportPopupMenu);
	mainToolBar->addWidget(exportButton);

	exportStatusLabel = new QLabel(this);
	exportStatusLabel->setText(tr("Exporting..."));
	exportStatusLabel->setVisible(false);
	statusBar()->addPermanentWidget(exportStatusLabel);

	for (IDownloadPlugin* plugin : downloadPluginManager->plugins()) {
		QPointer<IDownloadPlugin> pluginPtr(plugin);
		connect(plugin, &IDownloadPlugin::statusMessage, this, [this, pluginPtr](const QString& message) {
			statusBar()->showMessage(message, 5000);
			if (!pluginPtr || !workerPool) {
				return;
			}
			const auto info = activeDownloadJobs.value(pluginPtr.data());
			if (info.jobId != 0) {
				workerPool->updateJobMessage(info.jobId, message);
			}
		});
		connect(plugin, &IDownloadPlugin::downloadFinished, this,
				[this, pluginPtr](const QStringList&, bool success) {
					if (!pluginPtr) {
						return;
					}
					const auto info = activeDownloadJobs.value(pluginPtr.data());
					if (workerPool && info.jobId != 0) {
						const JobStatus status = success
							? JobStatus::Completed
							: (info.cancelRequested ? JobStatus::Cancelled : JobStatus::Failed);
						const QString message = success
							? QStringLiteral("Downloads completed")
							: (info.cancelRequested ? QStringLiteral("Downloads cancelled")
													: QStringLiteral("Downloads failed"));
						workerPool->resolvePlaceholder(info.jobId, status, message);
					}
					activeDownloadJobs.remove(pluginPtr.data());
				});
	}

	connect(createVegetationAction, &QAction::triggered, this, [this]() {
		if (!mapView) {
			QMessageBox::warning(this, "Error", "No map view available.");
			emit vegetationLoadFinished();
			return;
		}
		statusBar()->showMessage("Loading vegetation...");
		requestTargetCells([this](const QStringList& cellNames) {
			const QString lazFolder = QDir(workingDir).filePath("MapData_raw/laz");
			if (!cellNames.isEmpty()) {
				QSettings localSettings = SettingsDefaults::userSettings();
				const bool useDbscan = localSettings.value(SettingsDefaults::Keys::VegetationDbscanEnabled,
					SettingsDefaults::Vegetation::dbscanEnabled()).toBool();
				const double dbscanEps = localSettings.value(SettingsDefaults::Keys::VegetationDbscanEps,
					SettingsDefaults::Vegetation::dbscanEps()).toDouble();
				const int dbscanMinPoints = localSettings.value(SettingsDefaults::Keys::VegetationDbscanMinPoints,
					SettingsDefaults::Vegetation::dbscanMinPoints()).toInt();
				auto finishedCount = std::make_shared<int>(0);
				const int total = cellNames.size();
				for (const QString& cell : cellNames) {
					const QString lazPath = QDir(lazFolder).filePath(cell + ".laz");
					if (QFile::exists(lazPath)) {
						loadVegetationAsync(lazPath, dbscanEps, dbscanMinPoints,
							[this, cell, useDbscan, finishedCount, total](vtkSmartPointer<vtkPolyData> mesh) {
								if (mesh && mesh->GetNumberOfPoints() > 0) {
									addMeshToTab(cell, mesh, [useDbscan](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
										if (useDbscan) {
											win->addVegetationMesh(m, c);
										} else {
											win->addVegetationPoints(m, c);
										}
									});
									statusBar()->showMessage(
										QString("Vegetation loaded for cell %1: %2 points, %3 surfaces")
											.arg(cell)
											.arg(mesh->GetNumberOfPoints())
											.arg(mesh->GetNumberOfCells()),
										5000);
								} else {
									QMessageBox::warning(this, "Error", "No vegetation points found.");
									statusBar()->showMessage(QString("No vegetation found for cell %1.").arg(cell), 5000);
								}
								(*finishedCount)++;
								if (*finishedCount == total) {
									statusBar()->showMessage("Vegetation loading complete.", 5000);
									emit vegetationLoadFinished();
								}
						});
					} else {
						(*finishedCount)++;
						if (*finishedCount == total) {
							statusBar()->showMessage("Vegetation loading complete.", 5000);
							emit vegetationLoadFinished();
						}
					}
				}
			} else {
				QMessageBox::information(this, "Note", "Please select at least one cell.");
				emit vegetationLoadFinished();
			}
		});
	});

	auto triggerCreateAllSequence = [this]() {
		requestTargetCells([this](const QStringList& cells) {
			if (cells.isEmpty()) {
				if (mapView) {
					QMessageBox::information(this, "Create all", "Select at least one cell on the map.");
				} else {
					QMessageBox::warning(this, "Error", "No map view available.");
				}
				return;
			}
			enqueueCreateAllSequence(cells);
		});
	};

	connect(createAllButton, &QToolButton::clicked, this, triggerCreateAllSequence);
	connect(createAllAction, &QAction::triggered, this, triggerCreateAllSequence);

	connect(createTerrainAction, &QAction::triggered, this, [this]() {
		if (!mapView) {
			QMessageBox::warning(this, "Error", "No map view available.");
			emit terrainLoadFinished();
			return;
		}
		statusBar()->showMessage("Loading terrain...");
		const QString gtiffFolder = QDir(workingDir).filePath("MapData_raw/gtiff");
		requestTargetCells([this, gtiffFolder](const QStringList& cellNames) {
			if (!cellNames.isEmpty()) {
				auto finishedCount = std::make_shared<int>(0);
				const int total = cellNames.size();
				for (const QString& cell : cellNames) {
					const QString tifPath = QDir(gtiffFolder).filePath(cell + ".tif");
					if (QFile::exists(tifPath)) {
						loadTerrainAsync(tifPath, [this, cell, finishedCount, total](vtkSmartPointer<vtkPolyData> mesh) {
							if (mesh && mesh->GetNumberOfPoints() > 0) {
								addMeshToTab(cell, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
									win->addTerrainMesh(m, c);
								});
							} else {
								QMessageBox::warning(this, "Error", "No terrain found.");
							}
							(*finishedCount)++;
							if (*finishedCount == total) {
								statusBar()->showMessage("Terrain loading complete.", 5000);
								emit terrainLoadFinished();
							}
						});
					} else {
						(*finishedCount)++;
						if (*finishedCount == total) {
							statusBar()->showMessage("Terrain loading complete.", 5000);
							emit terrainLoadFinished();
						}
					}
				}
			} else {
				statusBar()->showMessage("No cells selected.");
				const QString tifPath = QFileDialog::getOpenFileName(this, "Select GeoTIFF", gtiffFolder, "*.tif");
				if (!tifPath.isEmpty()) {
					loadTerrainAsync(tifPath, [this, tifPath](vtkSmartPointer<vtkPolyData> mesh) {
						if (mesh && mesh->GetNumberOfPoints() > 0) {
							const QString cell = QFileInfo(tifPath).baseName();
							addMeshToTab(cell, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
								win->addTerrainMesh(m, c);
							});
						} else {
							QMessageBox::warning(this, "Error", "Mesh could not be created.");
						}
						emit terrainLoadFinished();
					});
				} else {
					emit terrainLoadFinished();
				}
			}
		});
	});

	connect(createBuildingsAction, &QAction::triggered, this, [this]() {
		if (!mapView) {
			QMessageBox::warning(this, "Error", "No map view available.");
			emit buildingsLoadFinished();
			return;
		}
		statusBar()->showMessage("Loading buildings...");
		const QString glmFolder = QDir(workingDir).filePath("MapData_raw/glm");
		requestTargetCells([this, glmFolder](const QStringList& cellNames) {
			if (!cellNames.isEmpty()) {
				auto finishedCount = std::make_shared<int>(0);
				const int total = cellNames.size();
				for (const QString& cell : cellNames) {
					const QString gmlPath = gmlPathForCell(cell, glmFolder);
					if (!gmlPath.isEmpty()) {
						loadBuildingsAsync(gmlPath, cell, [this, cell, finishedCount, total](vtkSmartPointer<vtkPolyData> mesh) {
							if (mesh && mesh->GetNumberOfPoints() > 0) {
								addMeshToTab(cell, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
									win->addBuildingsMesh(m, c);
								});
							} else {
								QMessageBox::warning(this, "Error", "No buildings found.");
							}
							(*finishedCount)++;
							if (*finishedCount == total) {
								statusBar()->showMessage("Building loading complete.", 5000);
								emit buildingsLoadFinished();
							}
						});
					} else {
						(*finishedCount)++;
						if (*finishedCount == total) {
							statusBar()->showMessage("Building loading complete.", 5000);
							emit buildingsLoadFinished();
						}
					}
				}
			} else {
					QMessageBox::information(this, "Note", "Please select at least one cell.");
				emit buildingsLoadFinished();
			}
		});
	});


	connect(toolbarDownloadAction, &QAction::triggered, this, [this]() {
		if (!mapView) {
			QMessageBox::warning(this, "Error", "No map view available.");
			return;
		}
		mapView->page()->runJavaScript(
			"(typeof selectedCells !== 'undefined' && selectedCells.length > 0)\n"
			"    ? selectedCells.map(c => Math.floor(c.x0/1000) + '_' + Math.floor(c.y0/1000))\n"
			"    : []",
			[this](const QVariant& result) {
				const QStringList cellNames = cellNamesFromJsResult(result);
				if (cellNames.isEmpty()) {
					QMessageBox::information(this, "Note", "Select at least one cell on the map.");
					return;
				}

				QMap<IDownloadPlugin*, QStringList> pluginCells;
				QStringList uncoveredCells;

				for (const QString& cell : cellNames) {
					const QStringList parts = cell.split('_');
					if (parts.size() != 2) {
						uncoveredCells << cell;
						continue;
					}
					bool okX = false;
					bool okY = false;
					const double x = parts[0].toDouble(&okX);
					const double y = parts[1].toDouble(&okY);
					if (!okX || !okY) {
						uncoveredCells << cell;
						continue;
					}
					IDownloadPlugin* plugin = downloadPluginManager->pluginForCell(x, y);
					if (plugin) {
						pluginCells[plugin] << cell;
					} else {
						uncoveredCells << cell;
					}
				}

				if (!uncoveredCells.isEmpty()) {
					QString msg = "No matching download plugin was found for the following cells:\n";
					for (const QString& cell : uncoveredCells) {
						msg += cell + "\n";
					}
					QMessageBox::warning(this, "Error", msg);
					return;
				}

				for (auto it = pluginCells.constBegin(); it != pluginCells.constEnd(); ++it) {
					IDownloadPlugin* plugin = it.key();
					const QStringList& cells = it.value();

					if (!plugin) {
						continue;
					}

					if (workerPool) {
						auto existingIt = activeDownloadJobs.find(plugin);
						if (existingIt != activeDownloadJobs.end() && existingIt->jobId != 0) {
							workerPool->resolvePlaceholder(existingIt->jobId, JobStatus::Cancelled,
								QStringLiteral("Download restarted"));
						}
						if (existingIt != activeDownloadJobs.end()) {
							activeDownloadJobs.erase(existingIt);
						}
					} else {
						activeDownloadJobs.remove(plugin);
					}

					DownloadJobInfo jobInfo;
					jobInfo.cancelRequested = false;

					const QString identifier = [plugin, &cells]() {
						if (cells.isEmpty()) {
							return plugin->pluginName();
						}
						if (cells.size() == 1) {
							return QStringLiteral("%1 (%2)").arg(plugin->pluginName(), cells.first());
						}
						return QStringLiteral("%1 (%2 +%3)")
							.arg(plugin->pluginName(), cells.first())
							.arg(cells.size() - 1);
					}();

					const QString initialMessage = QStringLiteral("Starting download for %1 cell(s)").arg(cells.size());
					statusBar()->showMessage(initialMessage, 5000);

					if (workerPool) {
						QPointer<IDownloadPlugin> pluginPtr(plugin);
						jobInfo.jobId = workerPool->addDownloadPlaceholder(
							identifier,
							true,
							initialMessage,
							[this, pluginPtr]() {
								if (!pluginPtr) {
									return;
								}
								auto info = activeDownloadJobs.value(pluginPtr.data());
								info.cancelRequested = true;
								activeDownloadJobs.insert(pluginPtr.data(), info);
								pluginPtr->cancelDownloads();
							});
					}

					activeDownloadJobs.insert(plugin, jobInfo);
					plugin->downloadData(this, workingDir, cells);
				}
			});
	});

	connect(exportButton, &QToolButton::clicked, this, [this]() {
		auto* meshWin = qobject_cast<MeshWindow*>(tabWidget->currentWidget());
		if (!meshWin) {
			QMessageBox::information(this, "Export", "Please select a mesh tab to export.");
			return;
		}
		auto* dlg = new ExportDialog(this);
		connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);
		dlg->setAvailablePlugins(exportPluginHandler->getPlugins());
		dlg->setLayers(meshWin->getSelectedMeshes());
		dlg->setCellName(meshWin->getCellName());
		dlg->setCellNames(meshWin->getCellNames());
		connect(dlg, &ExportDialog::exportRequested, this,
			[this](IExportPlugin* plugin,
				 const QList<vtkSmartPointer<vtkPolyData>>& meshes,
				 const QString& cellName,
				 const QVariantMap& options) {
			if (!workerPool) {
				QMessageBox::warning(this, "Export", "Background WorkerPool is not available.");
				return;
			}
			if (!plugin) {
				QMessageBox::warning(this, "Export", "Invalid export plugin.");
				return;
			}
			if (meshes.isEmpty()) {
				QMessageBox::warning(this, "Export", "No valid layers selected for export.");
				return;
			}
			QString exportName = plugin->pluginName();
			if (!cellName.isEmpty()) {
				exportName = QStringLiteral("%1 - %2").arg(cellName, exportName);
			}
			workerPool->addExportJob(exportName, plugin, meshes, cellName, options);
			statusBar()->showMessage(QStringLiteral("Export %1 started.").arg(exportName), 5000);
		});
		connect(dlg, &ExportDialog::batchExportRequested, this,
			[this](IExportPlugin* plugin,
				 const QList<MeshWindow*>& windows,
				 const QVariantMap& options) {
			if (!workerPool) {
				QMessageBox::warning(this, "Export", "Background WorkerPool is not available.");
				return;
			}
			if (!plugin) {
				QMessageBox::warning(this, "Export", "Invalid export plugin.");
				return;
			}
			if (windows.isEmpty()) {
				QMessageBox::information(this, "Export", "No mesh windows were provided for batch export.");
				return;
			}
			for (MeshWindow* window : windows) {
				if (!window) {
					continue;
				}
				auto meshes = window->getSelectedMeshes();
				if (meshes.isEmpty()) {
					continue;
				}
				QString cell = window->getCellName();
				if (cell.isEmpty()) {
					const QStringList cells = window->getCellNames();
					if (!cells.isEmpty()) {
						cell = cells.first();
					}
				}
				QString exportName = plugin->pluginName();
				if (!cell.isEmpty()) {
					exportName = QStringLiteral("%1 - %2").arg(cell, exportName);
				}
				workerPool->addExportJob(exportName, plugin, meshes, cell, options);
				statusBar()->showMessage(QStringLiteral("Export %1 started.").arg(exportName), 5000);
			}
		});
		dlg->show();
	});

	connect(exportAllAction, &QAction::triggered, this, [this]() {
		QList<MeshWindow*> meshWindows;
		for (int i = 0; i < tabWidget->count(); ++i) {
			if (auto* meshWin = qobject_cast<MeshWindow*>(tabWidget->widget(i))) {
				meshWindows << meshWin;
			}
		}
		if (meshWindows.isEmpty()) {
			QMessageBox::information(this, "Export all", "No mesh tab is open.");
			return;
		}
		auto* dlg = new ExportDialog(this);
		connect(dlg, &QDialog::finished, dlg, &QObject::deleteLater);
		dlg->setAvailablePlugins(exportPluginHandler->getPlugins());
		dlg->setBatchMeshWindows(meshWindows);
		dlg->setLayers(meshWindows.first()->getSelectedMeshes());
		dlg->setCellName(meshWindows.first()->getCellName());
		dlg->setCellNames(meshWindows.first()->getCellNames());
		connect(dlg, &ExportDialog::exportRequested, this,
			[this](IExportPlugin* plugin,
				 const QList<vtkSmartPointer<vtkPolyData>>& meshes,
				 const QString& cellName,
				 const QVariantMap& options) {
			if (!workerPool) {
				QMessageBox::warning(this, "Export", "Background WorkerPool is not available.");
				return;
			}
			if (!plugin) {
				QMessageBox::warning(this, "Export", "Invalid export plugin.");
				return;
			}
			if (meshes.isEmpty()) {
				QMessageBox::warning(this, "Export", "No valid layers selected for export.");
				return;
			}
			QString exportName = plugin->pluginName();
			if (!cellName.isEmpty()) {
				exportName = QStringLiteral("%1 - %2").arg(cellName, exportName);
			}
			workerPool->addExportJob(exportName, plugin, meshes, cellName, options);
			statusBar()->showMessage(QStringLiteral("Export %1 started.").arg(exportName), 5000);
		});
		connect(dlg, &ExportDialog::batchExportRequested, this,
			[this](IExportPlugin* plugin,
				 const QList<MeshWindow*>& windows,
				 const QVariantMap& options) {
			if (!workerPool) {
				QMessageBox::warning(this, "Export", "Background WorkerPool is not available.");
				return;
			}
			if (!plugin) {
				QMessageBox::warning(this, "Export", "Invalid export plugin.");
				return;
			}
			if (windows.isEmpty()) {
				QMessageBox::information(this, "Export", "No mesh windows were provided for batch export.");
				return;
			}
			for (MeshWindow* window : windows) {
				if (!window) {
					continue;
				}
				auto meshes = window->getSelectedMeshes();
				if (meshes.isEmpty()) {
					continue;
				}
				QString cell = window->getCellName();
				if (cell.isEmpty()) {
					const QStringList cells = window->getCellNames();
					if (!cells.isEmpty()) {
						cell = cells.first();
					}
				}
				QString exportName = plugin->pluginName();
				if (!cell.isEmpty()) {
					exportName = QStringLiteral("%1 - %2").arg(cell, exportName);
				}
				workerPool->addExportJob(exportName, plugin, meshes, cell, options);
				statusBar()->showMessage(QStringLiteral("Export %1 started.").arg(exportName), 5000);
			}
		});
		dlg->show();
	});
}

MainWindow::~MainWindow() = default;

void MainWindow::openSettingsDialog() {
	auto* dialog = new SettingsDialog(this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->setWorkingDir(workingDir);

	connect(dialog, &QDialog::accepted, this, [this, dialog]() {
		const QString selectedDir = dialog->getWorkingDir();
		if (!selectedDir.isEmpty() && selectedDir != workingDir) {
			workingDir = selectedDir;
			if (bridge) {
				bridge->setWorkingDir(workingDir);
			}
		}

		QSettings settings = SettingsDefaults::userSettings();
		const int maxThreads = settings.value(SettingsDefaults::Keys::WorkerPoolMaxThreads,
			SettingsDefaults::WorkerPool::maxThreads()).toInt();
		if (workerPool) {
			workerPool->setMaxThreadCount(maxThreads);
		}
	});

	dialog->open();
}

int MainWindow::findTabForCell(const QString& cellName) {
	if (!tabWidget) {
		return -1;
	}
	const QString label = meshTabLabel(cellName);
	for (int i = 0; i < tabWidget->count(); ++i) {
		if (tabWidget->tabText(i) == label) {
			return i;
		}
	}
	return -1;
}

void MainWindow::requestTargetCells(const std::function<void(const QStringList&)>& callback) {
	if (!callback) {
		return;
	}
	if (!mapView) {
		callback({});
		return;
	}
	mapView->page()->runJavaScript(kSelectedCellsScript, [this, callback](const QVariant& result) {
		callback(cellNamesFromJsResult(result));
	});
}

void MainWindow::finishCreateAllSequence(quint64 jobId, JobStatus status, const QString& message) {
	std::shared_ptr<CreateAllRequest> request;
	if (createAllRequests.contains(jobId)) {
		request = createAllRequests.take(jobId);
	}
	if (request) {
		request->finished = true;
		finalizeCreateAllCells(request, status);
	}
	if (workerPool && jobId != 0) {
		workerPool->resolvePlaceholder(jobId, status, message);
	}
	if (request) {
		QString statusText;
		switch (status) {
			case JobStatus::Completed:
				statusText = tr("Create all completed (%1)").arg(request->label);
				break;
			case JobStatus::Cancelled:
				statusText = tr("Create all cancelled (%1)").arg(request->label);
				break;
			case JobStatus::Failed:
				statusText = tr("Create all finished with errors (%1)").arg(request->label);
				break;
			default:
				statusText = tr("Create all finished (%1)").arg(request->label);
				break;
		}
		statusBar()->showMessage(statusText, 5000);
	}
}

void MainWindow::enqueueCreateAllSequence(const QStringList& cells) {
	if (cells.isEmpty()) {
		return;
	}

	auto request = std::make_shared<CreateAllRequest>();
	request->cells = cells;
	request->label = createAllLabelForCells(cells);
	request->stageIndex = 0;
	request->hadError = false;
	request->cancellationRequested = false;
	request->finished = false;
	request->currentStageType = JobType::Terrain;
	request->jobId = createCreateAllPlaceholder(request);
	if (request->jobId == 0) {
		QMessageBox::warning(this, "Create all", tr("The job could not be created."));
		return;
	}
	ensureCreateAllCellJobs(request);
	createAllRequests.insert(request->jobId, request);
	startCreateAllRequest(request);
}

void MainWindow::startCreateAllRequest(const std::shared_ptr<CreateAllRequest>& request) {
	if (!request || request->finished) {
		return;
	}
	updateCreateAllPlaceholder(request->jobId, JobStatus::Running,
		tr("Creating terrain (%1)").arg(request->label));
	statusBar()->showMessage(tr("Create all started (%1)").arg(request->label), 5000);
	runCreateAllStage(request);
}

void MainWindow::runCreateAllStage(const std::shared_ptr<CreateAllRequest>& request) {
	if (!request || request->finished) {
		return;
	}
	if (request->cancellationRequested) {
		finishCreateAllSequence(request->jobId, JobStatus::Cancelled, tr("Cancelled"));
		return;
	}
	switch (request->stageIndex) {
		case 0:
			runCreateAllTerrain(request);
			break;
		case 1:
			runCreateAllBuildings(request);
			break;
		case 2:
			runCreateAllVegetation(request);
			break;
		default: {
			const bool success = !request->hadError;
			const JobStatus status = success ? JobStatus::Completed : JobStatus::Failed;
			const QString resultMessage = success
				? tr("All steps completed")
				: tr("Completed with errors");
			finishCreateAllSequence(request->jobId, status, resultMessage);
			break;
		}
	}
}

void MainWindow::runCreateAllTerrain(const std::shared_ptr<CreateAllRequest>& request) {
	if (!request || request->finished) {
		return;
	}
	resetRequestStageTracking(request, JobType::Terrain);
	updateCreateAllPlaceholder(request->jobId, JobStatus::Running,
		tr("Creating terrain (%1)").arg(request->label));
	const QString stageLabel = createAllStageLabel(JobType::Terrain);
	const QString gtiffFolder = QDir(workingDir).filePath("MapData_raw/gtiff");
	const int total = request->pendingCells.size();
	if (total == 0) {
		if (request->cells.isEmpty()) {
			request->hadError = true;
			finishCreateAllSequence(request->jobId, JobStatus::Failed, tr("No cells selected"));
		} else {
			request->stageIndex = 1;
			QMetaObject::invokeMethod(this, [this, request]() {
				runCreateAllStage(request);
			}, Qt::QueuedConnection);
		}
		return;
	}
	auto finishedCount = std::make_shared<int>(0);
	std::weak_ptr<CreateAllRequest> weakRequest = request;
	auto handleCompletion = [this, weakRequest, finishedCount, total](const QString& cell, bool success) {
		auto req = weakRequest.lock();
		if (!req || req->finished) {
			return;
		}
		if (!success) {
			req->hadError = true;
		}
		req->pendingCells.remove(cell);
		const int completed = ++(*finishedCount);
		if (completed == total) {
			if (req->cancellationRequested) {
				finishCreateAllSequence(req->jobId, JobStatus::Cancelled, tr("Cancelled"));
				return;
			}
			req->stageIndex = 1;
			QMetaObject::invokeMethod(this, [this, req]() {
				runCreateAllStage(req);
			}, Qt::QueuedConnection);
		}
	};
	for (const QString& cell : request->cells) {
		if (request->cancellationRequested) {
			break;
		}
		if (!request->pendingCells.contains(cell)) {
			continue;
		}
		updateCellPlaceholder(request, cell, JobStatus::Running,
			tr("Creating %1").arg(stageLabel));
		const QString tifPath = QDir(gtiffFolder).filePath(cell + ".tif");
		if (!QFile::exists(tifPath)) {
			if (auto req = weakRequest.lock()) {
				if (!req->finished) {
					statusBar()->showMessage(tr("File missing (Terrain: %1)").arg(cell), 5000);
					updateCreateAllPlaceholder(req->jobId, JobStatus::Running,
						tr("Missing data (Terrain: %1)").arg(cell));
					updateCellPlaceholder(req, cell, JobStatus::Failed,
						tr("Missing data (%1)").arg(stageLabel));
				}
			}
			handleCompletion(cell, false);
			continue;
		}
		loadTerrainAsync(tifPath, [this, weakRequest, cell, handleCompletion, stageLabel](vtkSmartPointer<vtkPolyData> mesh) {
			const bool success = mesh && mesh->GetNumberOfPoints() > 0;
			auto req = weakRequest.lock();
			if (req && !req->finished) {
				if (success) {
					addMeshToTab(cell, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
						win->addTerrainMesh(m, c);
					});
					statusBar()->showMessage(tr("Terrain created for %1").arg(cell), 5000);
					updateCellPlaceholder(req, cell, JobStatus::Running,
						tr("%1 created").arg(stageLabel));
				} else {
					statusBar()->showMessage(tr("Error (Terrain: %1)").arg(cell), 5000);
					updateCreateAllPlaceholder(req->jobId, JobStatus::Running,
						tr("Error (Terrain: %1)").arg(cell));
					updateCellPlaceholder(req, cell, JobStatus::Failed,
						tr("Error (%1)").arg(stageLabel));
				}
			}
			handleCompletion(cell, success);
		});
	}
}

void MainWindow::runCreateAllBuildings(const std::shared_ptr<CreateAllRequest>& request) {
	if (!request || request->finished) {
		return;
	}
	resetRequestStageTracking(request, JobType::Buildings);
	updateCreateAllPlaceholder(request->jobId, JobStatus::Running,
		tr("Creating buildings (%1)").arg(request->label));
	const QString stageLabel = createAllStageLabel(JobType::Buildings);
	const QString glmFolder = QDir(workingDir).filePath("MapData_raw/glm");
	const int total = request->pendingCells.size();
	if (total == 0) {
		request->stageIndex = 2;
		QMetaObject::invokeMethod(this, [this, request]() {
			runCreateAllStage(request);
		}, Qt::QueuedConnection);
		return;
	}
	auto finishedCount = std::make_shared<int>(0);
	std::weak_ptr<CreateAllRequest> weakRequest = request;
	auto handleCompletion = [this, weakRequest, finishedCount, total](const QString& cell, bool success) {
		auto req = weakRequest.lock();
		if (!req || req->finished) {
			return;
		}
		if (!success) {
			req->hadError = true;
		}
		req->pendingCells.remove(cell);
		const int completed = ++(*finishedCount);
		if (completed == total) {
			if (req->cancellationRequested) {
				finishCreateAllSequence(req->jobId, JobStatus::Cancelled, tr("Cancelled"));
				return;
			}
			req->stageIndex = 2;
			QMetaObject::invokeMethod(this, [this, req]() {
				runCreateAllStage(req);
			}, Qt::QueuedConnection);
		}
	};
	for (const QString& cell : request->cells) {
		if (request->cancellationRequested) {
			break;
		}
		if (!request->pendingCells.contains(cell)) {
			continue;
		}
		updateCellPlaceholder(request, cell, JobStatus::Running,
			tr("Creating %1").arg(stageLabel));
		const QString gmlPath = gmlPathForCell(cell, glmFolder);
		if (gmlPath.isEmpty()) {
			if (auto req = weakRequest.lock()) {
				if (!req->finished) {
					statusBar()->showMessage(tr("File missing (Buildings: %1)").arg(cell), 5000);
					updateCreateAllPlaceholder(req->jobId, JobStatus::Running,
						tr("Missing data (Buildings: %1)").arg(cell));
					updateCellPlaceholder(req, cell, JobStatus::Failed,
						tr("Missing data (%1)").arg(stageLabel));
				}
			}
			handleCompletion(cell, false);
			continue;
		}
		loadBuildingsAsync(gmlPath, cell, [this, weakRequest, cell, handleCompletion, stageLabel](vtkSmartPointer<vtkPolyData> mesh) {
			const bool success = mesh && mesh->GetNumberOfPoints() > 0;
			auto req = weakRequest.lock();
			if (req && !req->finished) {
				if (success) {
					addMeshToTab(cell, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
						win->addBuildingsMesh(m, c);
					});
					statusBar()->showMessage(tr("Buildings created for %1").arg(cell), 5000);
					updateCellPlaceholder(req, cell, JobStatus::Running,
						tr("%1 created").arg(stageLabel));
				} else {
					statusBar()->showMessage(tr("Error (Buildings: %1)").arg(cell), 5000);
					updateCreateAllPlaceholder(req->jobId, JobStatus::Running,
						tr("Error (Buildings: %1)").arg(cell));
					updateCellPlaceholder(req, cell, JobStatus::Failed,
						tr("Error (%1)").arg(stageLabel));
				}
			}
			handleCompletion(cell, success);
		});
	}
}

void MainWindow::runCreateAllVegetation(const std::shared_ptr<CreateAllRequest>& request) {
	if (!request || request->finished) {
		return;
	}
	resetRequestStageTracking(request, JobType::Vegetation);
	updateCreateAllPlaceholder(request->jobId, JobStatus::Running,
		tr("Creating vegetation (%1)").arg(request->label));
	const QString stageLabel = createAllStageLabel(JobType::Vegetation);
	const QString lazFolder = QDir(workingDir).filePath("MapData_raw/laz");
	const int total = request->pendingCells.size();
	if (total == 0) {
		request->stageIndex = 3;
		QMetaObject::invokeMethod(this, [this, request]() {
			runCreateAllStage(request);
		}, Qt::QueuedConnection);
		return;
	}
	QSettings localSettings = SettingsDefaults::userSettings();
	const bool useDbscan = localSettings.value(SettingsDefaults::Keys::VegetationDbscanEnabled,
		SettingsDefaults::Vegetation::dbscanEnabled()).toBool();
	const double dbscanEps = localSettings.value(SettingsDefaults::Keys::VegetationDbscanEps,
		SettingsDefaults::Vegetation::dbscanEps()).toDouble();
	const int dbscanMinPoints = localSettings.value(SettingsDefaults::Keys::VegetationDbscanMinPoints,
		SettingsDefaults::Vegetation::dbscanMinPoints()).toInt();
	auto finishedCount = std::make_shared<int>(0);
	std::weak_ptr<CreateAllRequest> weakRequest = request;
	auto handleCompletion = [this, weakRequest, finishedCount, total](const QString& cell, bool success) {
		auto req = weakRequest.lock();
		if (!req || req->finished) {
			return;
		}
		if (!success) {
			req->hadError = true;
		}
		req->pendingCells.remove(cell);
		const int completed = ++(*finishedCount);
		if (completed == total) {
			if (req->cancellationRequested) {
				finishCreateAllSequence(req->jobId, JobStatus::Cancelled, tr("Cancelled"));
				return;
			}
			req->stageIndex = 3;
			QMetaObject::invokeMethod(this, [this, req]() {
				runCreateAllStage(req);
			}, Qt::QueuedConnection);
		}
	};
	for (const QString& cell : request->cells) {
		if (request->cancellationRequested) {
			break;
		}
		if (!request->pendingCells.contains(cell)) {
			continue;
		}
		updateCellPlaceholder(request, cell, JobStatus::Running,
			tr("Creating %1").arg(stageLabel));
		const QString lazPath = QDir(lazFolder).filePath(cell + ".laz");
		if (!QFile::exists(lazPath)) {
			if (auto req = weakRequest.lock()) {
				if (!req->finished) {
					statusBar()->showMessage(tr("File missing (Vegetation: %1)").arg(cell), 5000);
					updateCreateAllPlaceholder(req->jobId, JobStatus::Running,
						tr("Missing data (Vegetation: %1)").arg(cell));
					updateCellPlaceholder(req, cell, JobStatus::Failed,
						tr("Missing data (%1)").arg(stageLabel));
				}
			}
			handleCompletion(cell, false);
			continue;
		}
		loadVegetationAsync(lazPath, dbscanEps, dbscanMinPoints,
			[this, weakRequest, cell, handleCompletion, useDbscan, stageLabel](vtkSmartPointer<vtkPolyData> mesh) {
				const bool success = mesh && mesh->GetNumberOfPoints() > 0;
				auto req = weakRequest.lock();
				if (req && !req->finished) {
					if (success) {
						addMeshToTab(cell, mesh, [useDbscan](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
							if (useDbscan) {
								win->addVegetationMesh(m, c);
							} else {
								win->addVegetationPoints(m, c);
							}
						});
						statusBar()->showMessage(tr("Vegetation created for %1").arg(cell), 5000);
						updateCellPlaceholder(req, cell, JobStatus::Completed,
							tr("%1 created").arg(stageLabel));
					} else {
						statusBar()->showMessage(tr("Error (Vegetation: %1)").arg(cell), 5000);
						updateCreateAllPlaceholder(req->jobId, JobStatus::Running,
							tr("Error (Vegetation: %1)").arg(cell));
						updateCellPlaceholder(req, cell, JobStatus::Failed,
							tr("Error (%1)").arg(stageLabel));
					}
				}
				handleCompletion(cell, success);
			});
	}
}

void MainWindow::updateCreateAllPlaceholder(quint64 jobId, JobStatus status, const QString& message) {
	if (!workerPool || jobId == 0) {
		return;
	}
	workerPool->updatePlaceholderStatus(jobId, status, message);
}

void MainWindow::cancelCreateAllJob(quint64 jobId) {
	std::shared_ptr<CreateAllRequest> request;
	if (createAllRequests.contains(jobId)) {
		request = createAllRequests.value(jobId);
	}
	if (!request) {
		if (workerPool && jobId != 0) {
			workerPool->resolvePlaceholder(jobId, JobStatus::Cancelled, tr("Cancelled"));
		}
		return;
	}
	if (request->finished) {
		return;
	}
	request->cancellationRequested = true;
	finishCreateAllSequence(jobId, JobStatus::Cancelled, tr("Cancelled"));
}

quint64 MainWindow::createCreateAllPlaceholder(const std::shared_ptr<CreateAllRequest>& request) {
	if (!workerPool || !request) {
		return 0;
	}
	auto jobIdHolder = std::make_shared<quint64>(0);
	std::weak_ptr<CreateAllRequest> weakRequest = request;
	std::function<void()> cancelCallback = [this, jobIdHolder, weakRequest]() {
		QMetaObject::invokeMethod(this, [this, jobIdHolder, weakRequest]() {
			auto req = weakRequest.lock();
			if (req) {
				req->cancellationRequested = true;
			}
			cancelCreateAllJob(*jobIdHolder);
		}, Qt::QueuedConnection);
	};
	const QString initialMessage = tr("Initializing (%1)").arg(request->label);
	const quint64 jobId = workerPool->addPlaceholderJob(
		JobType::CreateAll,
		request->label,
		JobStatus::Running,
		true,
		initialMessage,
		cancelCallback);
	*jobIdHolder = jobId;
	return jobId;
}

void MainWindow::ensureCreateAllCellJobs(const std::shared_ptr<CreateAllRequest>& request) {
	if (!request) {
		return;
	}
	for (const QString& cell : request->cells) {
		if (request->cellJobIds.contains(cell)) {
			continue;
		}
		request->cellStatuses.insert(cell, JobStatus::Pending);
		if (!workerPool) {
			continue;
		}
		const quint64 jobId = workerPool->addPlaceholderJob(
			JobType::CreateAll,
			cell,
			JobStatus::Pending,
			false,
			tr("Pending"),
			{});
		if (jobId != 0) {
			request->cellJobIds.insert(cell, jobId);
		}
	}
}

QString MainWindow::createAllLabelForCells(const QStringList& cells) const {
	return createAllPreviewLabel(cells);
}

QString MainWindow::createAllStageLabel(JobType stage) const {
	return jobTypeLabel(stage);
}

void MainWindow::updateCellPlaceholder(const std::shared_ptr<CreateAllRequest>& request, const QString& cell,
	JobStatus status, const QString& message) {
	if (!request) {
		return;
	}
	request->cellStatuses.insert(cell, status);
	if (!workerPool) {
		return;
	}
	const quint64 jobId = request->cellJobIds.value(cell, 0);
	if (jobId == 0) {
		return;
	}
	workerPool->updatePlaceholderStatus(jobId, status, message);
}

void MainWindow::finalizeCreateAllCells(const std::shared_ptr<CreateAllRequest>& request, JobStatus finalStatus) {
	if (!request) {
		return;
	}
	for (auto it = request->cellJobIds.begin(); it != request->cellJobIds.end(); ++it) {
		const QString& cell = it.key();
		JobStatus status = request->cellStatuses.value(cell, finalStatus);
		if (status == JobStatus::Pending || status == JobStatus::Running) {
			status = finalStatus;
		}
		request->cellStatuses.insert(cell, status);
		const quint64 jobId = it.value();
		if (!workerPool || jobId == 0) {
			continue;
		}
		workerPool->resolvePlaceholder(jobId, status, QString());
		it.value() = 0;
	}
}

void MainWindow::handleChildJobCancellation(JobType type, const QString& identifier) {
	std::shared_ptr<CreateAllRequest> target;
	for (auto it = createAllRequests.constBegin(); it != createAllRequests.constEnd(); ++it) {
		auto request = it.value();
		if (!request || request->finished) {
			continue;
		}
		if (request->currentStageType != type) {
			continue;
		}
		if (!request->pendingCells.contains(identifier)) {
			continue;
		}
		target = request;
		break;
	}
	if (!target) {
		return;
	}
	const QString typeLabel = jobTypeLabel(type);
	const QString message = tr("Child job cancelled (%1: %2)").arg(typeLabel, identifier);
	target->pendingCells.remove(identifier);
	target->cancellationRequested = true;
	updateCellPlaceholder(target, identifier, JobStatus::Cancelled,
		tr("Cancelled (%1)").arg(typeLabel));
	updateCreateAllPlaceholder(target->jobId, JobStatus::Cancelled, message);
	statusBar()->showMessage(message, 5000);
	finishCreateAllSequence(target->jobId, JobStatus::Cancelled, message);
}

void MainWindow::resetRequestStageTracking(const std::shared_ptr<CreateAllRequest>& request, JobType stageType) {
	if (!request) {
		return;
	}
	request->currentStageType = stageType;
	request->pendingCells.clear();
	for (const QString& cell : request->cells) {
		const JobStatus status = request->cellStatuses.value(cell, JobStatus::Pending);
		if (status == JobStatus::Failed || status == JobStatus::Cancelled || status == JobStatus::Completed) {
			continue;
		}
		request->pendingCells.insert(cell);
	}
}

void MainWindow::loadTerrainAsync(const QString& tiffPath, std::function<void(vtkSmartPointer<vtkPolyData>)> callback) {
	if (!workerPool) {
		if (callback) {
			callback(nullptr);
		}
		return;
	}
	const QString cellName = QFileInfo(tiffPath).baseName();

	auto doneConn = std::make_shared<QMetaObject::Connection>();
	auto failConn = std::make_shared<QMetaObject::Connection>();

	*doneConn = connect(workerPool, &WorkerPool::terrainCompleted, this,
		[this, cellName, callback, doneConn, failConn](const QString& finishedCell, vtkSmartPointer<vtkPolyData> mesh) {
			if (finishedCell != cellName) {
				return;
			}
			disconnect(*doneConn);
			disconnect(*failConn);
			if (callback) {
				callback(mesh);
			}
		}, Qt::QueuedConnection);

	*failConn = connect(workerPool, &WorkerPool::jobFailed, this,
		[cellName, callback, doneConn, failConn](const QString& identifier, JobType type, const QString&) {
			if (type != JobType::Terrain || identifier != cellName) {
				return;
			}
			disconnect(*doneConn);
			disconnect(*failConn);
			if (callback) {
				callback(nullptr);
			}
		}, Qt::QueuedConnection);

	workerPool->addTerrainJob(cellName, tiffPath);
}

void MainWindow::loadBuildingsAsync(const QString& gmlPath, const QString& cellName, std::function<void(vtkSmartPointer<vtkPolyData>)> callback) {
	if (!workerPool) {
		if (callback) {
			callback(nullptr);
		}
		return;
	}

	auto doneConn = std::make_shared<QMetaObject::Connection>();
	auto failConn = std::make_shared<QMetaObject::Connection>();

	*doneConn = connect(workerPool, &WorkerPool::buildingsCompleted, this,
		[cellName, callback, doneConn, failConn](const QString& finishedCell, vtkSmartPointer<vtkPolyData> mesh) {
			if (finishedCell != cellName) {
				return;
			}
			disconnect(*doneConn);
			disconnect(*failConn);
			if (callback) {
				callback(mesh);
			}
		}, Qt::QueuedConnection);

	*failConn = connect(workerPool, &WorkerPool::jobFailed, this,
		[cellName, callback, doneConn, failConn](const QString& identifier, JobType type, const QString&) {
			if (type != JobType::Buildings || identifier != cellName) {
				return;
			}
			disconnect(*doneConn);
			disconnect(*failConn);
			if (callback) {
				callback(nullptr);
			}
		}, Qt::QueuedConnection);

	workerPool->addBuildingsJob(cellName, gmlPath);
}

void MainWindow::loadVegetationAsync(const QString& lazPath, double eps, int minPoints, std::function<void(vtkSmartPointer<vtkPolyData>)> callback) {
	if (!workerPool) {
		if (callback) {
			callback(nullptr);
		}
		return;
	}
	const QString cellName = QFileInfo(lazPath).baseName();

	auto doneConn = std::make_shared<QMetaObject::Connection>();
	auto failConn = std::make_shared<QMetaObject::Connection>();

	*doneConn = connect(workerPool, &WorkerPool::vegetationCompleted, this,
		[cellName, callback, doneConn, failConn](const QString& finishedCell, vtkSmartPointer<vtkPolyData> mesh) {
			if (finishedCell != cellName) {
				return;
			}
			disconnect(*doneConn);
			disconnect(*failConn);
			if (callback) {
				callback(mesh);
			}
		}, Qt::QueuedConnection);

	*failConn = connect(workerPool, &WorkerPool::jobFailed, this,
		[cellName, callback, doneConn, failConn](const QString& identifier, JobType type, const QString&) {
			if (type != JobType::Vegetation || identifier != cellName) {
				return;
			}
			disconnect(*doneConn);
			disconnect(*failConn);
			if (callback) {
				callback(nullptr);
			}
		}, Qt::QueuedConnection);

	// Die Vegetationsklassen der LAZ-Daten unterscheiden sich je Bundesland; das zuständige Plugin kann sie vorgeben.
	QString classification;
	const QStringList parts = cellName.split('_');
	if (parts.size() == 2 && downloadPluginManager) {
		bool okX = false;
		bool okY = false;
		const double x = parts[0].toDouble(&okX);
		const double y = parts[1].toDouble(&okY);
		if (okX && okY) {
			if (IDownloadPlugin* plugin = downloadPluginManager->pluginForCell(x, y)) {
				classification = plugin->vegetationClassification();
			}
		}
	}
	workerPool->addVegetationJob(cellName, lazPath, eps, minPoints, classification);
}

void MainWindow::loadAllLayersAsync(const QString& tiffPath, const QString& gmlPath, const QString& cellName,
									const QString& lazPath, double eps, int minPoints) {
	if (!cellName.isEmpty() && QFile::exists(tiffPath)) {
		loadTerrainAsync(tiffPath, [this, cellName](vtkSmartPointer<vtkPolyData> mesh) {
			if (mesh && mesh->GetNumberOfPoints() > 0) {
				addMeshToTab(cellName, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
					win->addTerrainMesh(m, c);
				});
			}
		});
	}
	if (!cellName.isEmpty() && QFile::exists(gmlPath)) {
		loadBuildingsAsync(gmlPath, cellName, [this, cellName](vtkSmartPointer<vtkPolyData> mesh) {
			if (mesh && mesh->GetNumberOfPoints() > 0) {
				addMeshToTab(cellName, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
					win->addBuildingsMesh(m, c);
				});
			}
		});
	}
	if (!cellName.isEmpty() && QFile::exists(lazPath)) {
		loadVegetationAsync(lazPath, eps, minPoints, [this, cellName](vtkSmartPointer<vtkPolyData> mesh) {
			if (mesh && mesh->GetNumberOfPoints() > 0) {
				addMeshToTab(cellName, mesh, [](MeshWindow* win, vtkSmartPointer<vtkPolyData> m, const QString& c) {
					win->addVegetationMesh(m, c);
				});
			}
		});
	}
}

void MainWindow::addMeshToTab(const QString& cell,
							  vtkSmartPointer<vtkPolyData> mesh,
							  std::function<void(MeshWindow*, vtkSmartPointer<vtkPolyData>, const QString&)> addFunc) {
	if (!mesh || !addFunc) {
		return;
	}

	if (QThread::currentThread() != qApp->thread()) {
		QMetaObject::invokeMethod(this, [this, cell, mesh, addFunc]() {
			addMeshToTab(cell, mesh, addFunc);
		}, Qt::QueuedConnection);
		return;
	}

	MeshWindow* meshWindow = ensureMeshWindow(cell);
	if (!meshWindow) {
		QMessageBox::critical(this, "Error", "MeshWindow could not be created.");
		return;
	}

	addFunc(meshWindow, mesh, cell);
}

void MainWindow::setupWorkerPoolConnections() {
	if (!workerPool) {
		return;
	}

	connect(workerPool, &WorkerPool::jobFailed, this,
		[this](const QString& identifier, JobType type, const QString& error) {
			const QString typeLabel = jobTypeLabel(type);
			QMessageBox::warning(this, "Processing failed",
								 QString("%1 for cell %2: %3").arg(typeLabel, identifier, error));
			statusBar()->showMessage(QString("%1 failed for %2").arg(typeLabel, identifier), 5000);
			if (type != JobType::CreateAll) {
				for (auto it = createAllRequests.begin(); it != createAllRequests.end(); ++it) {
					const auto& request = it.value();
					if (!request || request->finished) {
						continue;
					}
					if (request->cells.contains(identifier)) {
						request->hadError = true;
						updateCreateAllPlaceholder(it.key(), JobStatus::Running,
							tr("Error (%1: %2)").arg(typeLabel, identifier));
					}
				}
			}
		});

	connect(workerPool, &WorkerPool::jobUpdated, this,
		[this](const WorkerPool::JobSnapshot& snapshot) {
			const bool relevantType = snapshot.type == JobType::Terrain
				|| snapshot.type == JobType::Buildings
				|| snapshot.type == JobType::Vegetation;
			if (!relevantType) {
				return;
			}
			if (snapshot.status == JobStatus::Cancelled) {
				handleChildJobCancellation(snapshot.type, snapshot.identifier);
			}
		});

	connect(workerPool, &WorkerPool::jobAdded, this,
		[this](const WorkerPool::JobSnapshot& snapshot) {
			jobTypeById.insert(snapshot.id, snapshot.type);
			if (snapshot.type == JobType::Export) {
				++activeExportJobs;
				if (exportStatusLabel) {
					exportStatusLabel->setVisible(true);
				}
			}
		});

	connect(workerPool, &WorkerPool::jobRemoved, this,
		[this](quint64 jobId) {
			const JobType type = jobTypeById.value(jobId, JobType::Terrain);
			jobTypeById.remove(jobId);
			if (type == JobType::Export) {
				if (activeExportJobs > 0) {
					--activeExportJobs;
				}
				if (activeExportJobs == 0) {
					if (exportStatusLabel) {
						exportStatusLabel->setVisible(false);
					}
				}
			}
		});

	connect(workerPool, &WorkerPool::exportCompleted, this,
		[this](const QString& exportName, const QString& result) {
			statusBar()->showMessage(QStringLiteral("Export %1 completed: %2").arg(exportName, result), 5000);
		});
}

MeshWindow* MainWindow::ensureMeshWindow(const QString& cell) {
	if (!tabWidget) {
		return nullptr;
	}

	int tabIndex = findTabForCell(cell);
	if (tabIndex >= 0) {
		return qobject_cast<MeshWindow*>(tabWidget->widget(tabIndex));
	}

	QList<vtkSmartPointer<vtkPolyData>> empty;
	QStringList cells{cell};
	auto* meshWin = new MeshWindow(empty, empty, cells, this);
	tabWidget->addTab(meshWin, meshTabLabel(cell));
	tabWidget->setCurrentWidget(meshWin);
	return meshWin;
}

