Pipeline
├── scaler: StandardScaler
│     copy       = True
│     with_mean  = True
│     with_std   = True
└── knn: KNeighborsClassifier
      n_neighbors   = 4
      weights       = 'distance'
      metric        = 'minkowski'
      p             = 2
      metric_params = None
      algorithm     = 'auto'
      leaf_size     = 30
      n_jobs        = 3